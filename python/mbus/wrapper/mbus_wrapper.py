import os
import queue
import threading
from typing import Any, Callable, Optional

# Default QoS file path
DEFAULT_QOS_FILE_PATH = "/etc/mbus/config/mbus_qos.xml"

from cyclonedds.core import Listener
from cyclonedds.domain import DomainParticipant
from cyclonedds.pub import DataWriter, Publisher
from cyclonedds.qos_provider import QosProvider
from cyclonedds.sub import DataReader, Subscriber
from cyclonedds.topic import Topic


class _QueueListener(Listener):
	"""Listener callback."""

	def __init__(self, queue_obj: queue.Queue, max_samples: int):
		super().__init__()
		self._queue = queue_obj
		self._max_samples = max_samples

	def on_data_available(self, reader: DataReader):
		try:
			samples = reader.take(N=self._max_samples)
			if samples:
				for sample in samples:
					self._queue.put(sample)
		except Exception as exc:
			print(f"[Mbus Warning] on_data_available: {exc}")


class TopicWrapper:
	"""Thread-safe topic wrapper with lazy reader/writer initialization."""

	def __init__(self, node: "MbusNode", topic_name: str, data_type: Any, qos_name: str):
		self.node = node
		self.topic_name = topic_name
		self.data_type = data_type
		self.qos_name = qos_name

		qos = None
		if self.node.qos_provider and self.qos_name:
			try:
				qos = self.node.qos_provider.get_topic_qos(self.qos_name)
			except Exception as exc:
				print(
					f"[Mbus Warning] TopicWrapper __init__ qos_provider get_topic_qos "
					f"'{self.topic_name}': {exc}."
				)

		try:
			self.topic = Topic(self.node.participant, self.topic_name, self.data_type, qos=qos)
		except Exception as exc:
			raise RuntimeError(
				f"[Mbus Error] TopicWrapper __init__ Topic '{self.topic_name}': {exc}"
			) from exc

		self._pub = None
		self._writer = None
		self._sub = None
		self._reader = None

		self._lock = threading.Lock()
		self._callback = None
		self._queue = None
		self._thread = None
		self._stop_event = threading.Event()

	def _init_writer(self):
		if self._writer is None:
			try:
				pub_qos = (
					self.node.qos_provider.get_publisher_qos("mbus::common")
					if self.node.qos_provider
					else None
				)
				writer_qos = (
					self.node.qos_provider.get_datawriter_qos(self.qos_name)
					if self.node.qos_provider and self.qos_name
					else None
				)
			except Exception as exc:
				print(f"[Mbus Warning] TopicWrapper _init_writer qos_provider: {exc}.")
				pub_qos = None
				writer_qos = None

			try:
				self._pub = Publisher(self.node.participant, qos=pub_qos)
				self._writer = DataWriter(self._pub, self.topic, qos=writer_qos)
			except Exception as exc:
				raise RuntimeError(
					f"[Mbus Error] TopicWrapper _init_writer Publisher & DataWriter "
					f"'{self.topic_name}': {exc}"
				) from exc

	def _init_reader(self, dds_listener: Optional[Listener] = None):
		if self._reader is None:
			try:
				sub_qos = (
					self.node.qos_provider.get_subscriber_qos("mbus::common")
					if self.node.qos_provider
					else None
				)
				reader_qos = (
					self.node.qos_provider.get_datareader_qos(self.qos_name)
					if self.node.qos_provider and self.qos_name
					else None
				)
			except Exception as exc:
				print(f"[Mbus Warning] TopicWrapper _init_reader qos_provider: {exc}.")
				sub_qos = None
				reader_qos = None

			try:
				self._sub = Subscriber(self.node.participant, qos=sub_qos)
				self._reader = DataReader(self._sub, self.topic, qos=reader_qos, listener=dds_listener)
			except Exception as exc:
				raise RuntimeError(
					f"[Mbus Error] TopicWrapper _init_reader Subscriber & DataReader "
					f"'{self.topic_name}': {exc}"
				) from exc

	def write(self, msg: Any):
		if msg is None:
			raise ValueError(f"[Mbus Error] TopicWrapper write None to topic '{self.topic_name}'")
		if not isinstance(msg, self.data_type):
			raise TypeError(
				f"[Mbus Error] TopicWrapper write message type mismatch on topic '{self.topic_name}'"
			)

		with self._lock:
			self._init_writer()

		try:
			self._writer.write(msg)
		except Exception as exc:
			raise RuntimeError(f"[Mbus Error] TopicWrapper write: {exc}") from exc

	def take(self, N: int = 1) -> Any:
		if N <= 0:
			raise ValueError("Parameter N in take() must be >= 1.")

		with self._lock:
			self._init_reader()

		try:
			samples = self._reader.take(N=N)
			if N == 1:
				return samples[0] if samples else None
			return samples
		except Exception as exc:
			raise RuntimeError(f"[Mbus Error] TopicWrapper take: {exc}") from exc

	def set_listener(self, callback: Callable[[Any], None], max_samples: int = 1):
		if not callable(callback):
			raise TypeError("[Mbus Error] TopicWrapper set_listener callback must be callable.")
		if max_samples <= 0:
			raise ValueError("[Mbus Error] TopicWrapper set_listener max_samples must be >= 1.")

		with self._lock:
			if self._thread is not None:
				raise RuntimeError(
					f"[Mbus Error] TopicWrapper set_listener Listener already set on topic '{self.topic_name}'"
				)

			self._callback = callback
			self._queue = queue.Queue()
			listener = _QueueListener(self._queue, max_samples)
			self._init_reader(dds_listener=listener)

			self._thread = threading.Thread(target=self._worker_loop, daemon=True)
			self._thread.start()

	def _worker_loop(self):
		while not self._stop_event.is_set():
			try:
				sample = self._queue.get(block=True)
				if sample is None:
					break
				self._callback(sample)
			except queue.Empty:
				pass
			except Exception as exc:
				if not self._stop_event.is_set():
					print(f"[Mbus Error] TopicWrapper _worker_loop topic '{self.topic_name}': {exc}")

	def close(self):
		self._stop_event.set()

		if self._thread is not None and self._thread.is_alive():
			if self._queue is not None:
				try:
					while not self._queue.empty():
						self._queue.get_nowait()
				except queue.Empty:
					pass

				self._queue.put(None)

			self._thread.join(timeout=2.0)
			if self._thread.is_alive():
				print(f"[Mbus Warning] Topic {self.topic_name} worker thread forced exit after timeout")

		with self._lock:
			self._writer = None
			self._pub = None
			self._reader = None
			self._sub = None
			self.topic = None


class MbusNode:
	"""Domain-level topic factory."""

	def __init__(self, domain_id: int, qos_file_path: str = DEFAULT_QOS_FILE_PATH):
		if not isinstance(domain_id, int) or domain_id < 0:
			raise ValueError("domain_id must be a non-negative integer.")

		self.domain_id = domain_id
		self.qos_provider = None

		final_path = None
		abs_path = os.path.abspath(qos_file_path)
		if os.path.exists(abs_path):
			final_path = abs_path

		self._path_print(final_path)

		if final_path:
			try:
				self.qos_provider = QosProvider(f"file://{final_path}")
			except Exception as exc:
				print(
					f"[Mbus Error] Failed to parse QoS file '{final_path}': {exc}. "
					"Falling back to strictly WITHOUT QoS."
				)
				self.qos_provider = None

		try:
			if self.qos_provider:
				try:
					dp_qos = self.qos_provider.get_domain_participant_qos("mbus::common")
					self.participant = DomainParticipant(domain_id, qos=dp_qos)
				except Exception as exc:
					print(
						f"[Mbus Warning] Failed to get domain_participant_qos 'mbus::common': {exc}. "
						"Using default participant QoS."
					)
					self.participant = DomainParticipant(domain_id)
			else:
				self.participant = DomainParticipant(domain_id)
		except Exception as exc:
			raise RuntimeError(
				f"Failed to create CycloneDDS DomainParticipant on domain {domain_id}: {exc}"
			) from exc

		self._topics = {}
		self._lock = threading.Lock()

	def _path_print(self, path: str):
		if path:
			if path == DEFAULT_QOS_FILE_PATH:
				print(f"[Mbus Info] Using default QoS file: {path}")
			else:
				print(f"[Mbus Info] Using user-provided QoS file: {path}")
		else:
			print(f"[Mbus Info] QoS file not found. Running without QoS configuration: {path}")

	def create_topic(self, topic_name: str, data_type: Any, qos_name: str) -> TopicWrapper:
		if not topic_name or not isinstance(topic_name, str):
			raise ValueError("create_topic requires a valid string for topic_name.")
		if data_type is None:
			raise ValueError("create_topic requires a valid DDS data type.")
		if not qos_name or not isinstance(qos_name, str):
			raise ValueError("create_topic requires a valid string for qos_name.")

		with self._lock:
			if topic_name not in self._topics:
				self._topics[topic_name] = TopicWrapper(self, topic_name, data_type, qos_name)
			else:
				existing_type = self._topics[topic_name].data_type
				if existing_type != data_type:
					raise TypeError(
						f"Topic '{topic_name}' already created with type {existing_type}. "
						f"Cannot recreate with different type {data_type}."
					)

			return self._topics[topic_name]

	def destroy_topic(self, topic_name: str):
		with self._lock:
			wrapper = self._topics.pop(topic_name, None)

		if wrapper is not None:
			wrapper.close()

	def close(self):
		with self._lock:
			topic_names = list(self._topics.keys())

		for topic_name in topic_names:
			self.destroy_topic(topic_name)

		with self._lock:
			self.participant = None
			self.qos_provider = None


__all__ = ["MbusNode", "TopicWrapper"]
