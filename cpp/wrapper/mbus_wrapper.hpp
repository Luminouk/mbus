#ifndef MBUS_WRAPPER_HPP
#define MBUS_WRAPPER_HPP

#include <dds/core/ddscore.hpp> //must before "dds/core/QosProvider.hpp"
#include "dds/core/QosProvider.hpp"
#include "dds/dds.h"
#include "dds/dds.hpp"
#include "dds/ddsi/ddsi_serdata.h"
#include "dds/ddsrt/iovec.h"
#include "dds/features.hpp"
#include "dds/pub/DataWriter.hpp"
#include "dds/sub/DataReader.hpp"
#include "dds/sub/DataReaderListener.hpp"
#include "dds/topic/Topic.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mbus
{
    constexpr const char* DEFAULT_CFG_XML_PATH = "file:///etc/mbus/config/mbus_config.xml";
    constexpr const char* DEFAULT_QOS_XML_PATH = "file:///etc/mbus/config/mbus_qos.xml";
    enum class TopicRule
    {
        Pub = 0,
        Sub,
        PubSub,
    };

    struct TopicConfig
    {
        std::string topic_name;
        std::string qos_name;
        TopicRule rule = TopicRule::PubSub;
    };

    template <typename T>
    struct DdsData
    {
        T data;
        dds::sub::SampleInfo info;
    };

    struct CdrRawBuffer
    {
        std::vector<uint8_t> data;
        dds_sample_info_t info{};
    };

    class Error : public std::runtime_error
    {
    public:
        explicit Error(const std::string &message, dds_return_t code = DDS_RETCODE_OK)
            : std::runtime_error(message), code_(code)
        {
        }

        dds_return_t code() const noexcept
        {
            return code_;
        }

    private:
        dds_return_t code_;
    };

    template <typename T>
    class MbusTopic;

    class MbusContext
    {
    public:
        MbusContext(uint32_t domain_id,
                    std::string cfg_xml_path = DEFAULT_CFG_XML_PATH,
                    std::string qos_xml_path = DEFAULT_QOS_XML_PATH,
                    std::string common_qos_name = "mbus::common")
            : qos_provider_uri_(qos_xml_path), qos_provider_(qos_provider_uri_, common_qos_name)
        {
            // Set CYCLONEDDS_URI environment variable to point to the configuration XML file
            if (setenv("CYCLONEDDS_URI", cfg_xml_path.c_str(), 1) != 0)
            {
                throw Error("setenv(CYCLONEDDS_URI) failed", DDS_RETCODE_ERROR);
            }

            // Create DomainParticipant, Publisher and Subscriber with QoS from QosProvider
            auto participant_qos = qos_provider_.participant_qos();
            participant_ = dds::domain::DomainParticipant(domain_id, participant_qos);
            auto publisher_qos = qos_provider_.publisher_qos();
            publisher_ = dds::pub::Publisher(participant_, publisher_qos);
            auto subscriber_qos = qos_provider_.subscriber_qos();
            subscriber_ = dds::sub::Subscriber(participant_, subscriber_qos);
        }

        MbusContext(const MbusContext &) = delete;
        MbusContext &operator=(const MbusContext &) = delete;
        MbusContext(MbusContext &&) = delete;
        MbusContext &operator=(MbusContext &&) = delete;

        ~MbusContext() noexcept
        {
            registered_topics_.clear();
            try
            {
                if (!participant_.is_nil())
                {
                    participant_.close();
                }
            }
            catch (...)
            {
            }

            subscriber_ = dds::core::null;
            publisher_ = dds::core::null;
            participant_ = dds::core::null;
        }

        template <typename T>
        std::shared_ptr<MbusTopic<T>>
        register_topic(const TopicConfig &options,
                       typename MbusTopic<T>::ListenerCallback callback = {})
        {
            // Parameter validation
            if (options.topic_name.empty())
            {
                throw Error("topic_name is empty", DDS_RETCODE_BAD_PARAMETER);
            }
            if (options.qos_name.empty())
            {
                throw Error("qos_name is empty", DDS_RETCODE_BAD_PARAMETER);
            }

            // Check for duplicate topic registration
            std::lock_guard<std::mutex> lock(mutex_);
            if (registered_topics_.find(options.topic_name) != registered_topics_.end())
            {
                throw Error("topic already registered: " + options.topic_name,
                            DDS_RETCODE_PRECONDITION_NOT_MET);
            }

            // Create and store the topic
            auto topic = std::shared_ptr<MbusTopic<T>>(
                new MbusTopic<T>(participant_, publisher_, subscriber_, qos_provider_uri_,
                                 options, std::move(callback)));
            registered_topics_[options.topic_name] = topic; // Store weak reference
            return topic;
        }

        bool unregister_topic(const std::string &topic_name)
        {
            std::lock_guard<std::mutex> lock(mutex_);
            return registered_topics_.erase(topic_name) > 0;
        }

    private:
        std::string qos_provider_uri_;
        dds::core::QosProvider qos_provider_;
        dds::domain::DomainParticipant participant_ = dds::core::null;
        dds::pub::Publisher publisher_ = dds::core::null;
        dds::sub::Subscriber subscriber_ = dds::core::null;
        mutable std::mutex mutex_;
        std::unordered_map<std::string, std::weak_ptr<void>> registered_topics_;
    };

    template <typename T>
    class MbusTopic final
    {
    public:
        using ListenerCallback = std::function<void(MbusTopic<T> &)>;

        const std::string &topic_name() const noexcept
        {
            return topic_name_;
        }

        TopicRule rule() const noexcept
        {
            return rule_;
        }

        dds_return_t write(const T &data) noexcept
        {
            // Check if the writer is valid
            if (!owns_writer() || writer_ == dds::core::null)
            {
                return DDS_RETCODE_ILLEGAL_OPERATION;
            }

            // Write the data and handle exceptions
            try
            {
                writer_->write(data);
                return DDS_RETCODE_OK;
            }
            catch (const dds::core::Exception &)
            {
                return DDS_RETCODE_ERROR;
            }
            catch (...)
            {
                return DDS_RETCODE_ERROR;
            }
        }

        dds_return_t take(std::vector<DdsData<T>> &samples, uint32_t max_samples = 1U) noexcept
        {
            samples.clear();

            // Check if the reader is valid
            if (!owns_reader() || reader_ == dds::core::null)
            {
                return DDS_RETCODE_ILLEGAL_OPERATION;
            }
            if (max_samples == 0U)
            {
                return DDS_RETCODE_BAD_PARAMETER;
            }

            // Attempt to take samples and handle exceptions
            try
            {
                auto loaned = reader_.select().max_samples(max_samples).take();
                for (const auto &sample : loaned)
                {
                    if (!sample.info().valid())
                    {
                        continue;
                    }

                    samples.push_back(DdsData<T>{sample.data(), sample.info()});
                }
                return DDS_RETCODE_OK;
            }
            catch (const dds::core::Exception &)
            {
                return DDS_RETCODE_ERROR;
            }
            catch (...)
            {
                return DDS_RETCODE_ERROR;
            }
        }

        dds_return_t take_cdr(std::vector<CdrRawBuffer> &samples,
                              uint32_t max_samples = 1U) noexcept
        {
            samples.clear();

            // Check if the reader is valid
            if (!owns_reader() || reader_ == dds::core::null)
            {
                return DDS_RETCODE_ILLEGAL_OPERATION;
            }
            if (max_samples == 0U)
            {
                return DDS_RETCODE_BAD_PARAMETER;
            }

            // Attempt to take samples in CDR format and handle exceptions
            try
            {
                uint32_t samples_taken = 0;
                while (samples_taken < max_samples)
                {
                    struct ddsi_serdata *cdr_sample = nullptr;
                    dds_sample_info_t info;
                    std::memset(&info, 0, sizeof(info));

                    const dds_entity_t reader_entity = reader_->get_ddsc_entity();
                    const dds_return_t ret =
                        dds_takecdr(reader_entity, &cdr_sample, 1, &info, DDS_ANY_SAMPLE_STATE);

                    if (ret < 0)
                    {
                        return ret;
                    }
                    if (ret == 0 || !info.valid_data || cdr_sample == nullptr)
                    {
                        if (cdr_sample != nullptr)
                        {
                            ddsi_serdata_unref(cdr_sample);
                        }
                        break;
                    }

                    ddsrt_iovec_t iov;
                    std::memset(&iov, 0, sizeof(iov));
                    struct ddsi_serdata *ref_sample =
                        ddsi_serdata_to_ser_ref(cdr_sample, 0, ddsi_serdata_size(cdr_sample), &iov);
                    if (ref_sample == nullptr || iov.iov_base == nullptr)
                    {
                        ddsi_serdata_unref(cdr_sample);
                        return DDS_RETCODE_ERROR;
                    }

                    const auto *bytes = static_cast<const uint8_t *>(iov.iov_base);
                    CdrRawBuffer sample;
                    sample.info = info;
                    sample.data.assign(bytes, bytes + iov.iov_len);
                    samples.push_back(std::move(sample));

                    ddsi_serdata_to_ser_unref(ref_sample, &iov);
                    ddsi_serdata_unref(cdr_sample);

                    ++samples_taken;
                }
                return DDS_RETCODE_OK;
            }
            catch (const std::exception &)
            {
                return DDS_RETCODE_ERROR;
            }
            catch (...)
            {
                return DDS_RETCODE_ERROR;
            }
        }

        bool owns_writer() const noexcept
        {
            return rule() == TopicRule::Pub || rule() == TopicRule::PubSub;
        }

        bool owns_reader() const noexcept
        {
            return rule() == TopicRule::Sub || rule() == TopicRule::PubSub;
        }

    private:
        class ListenerAdapter final : public dds::sub::NoOpDataReaderListener<T>
        {
        public:
            explicit ListenerAdapter(MbusTopic<T> *owner) : owner_(owner) {}

            void on_data_available(dds::sub::DataReader<T> &) override
            {
                if (owner_ != nullptr)
                {
                    owner_->notify_listener();
                }
            }

        private:
            MbusTopic<T> *owner_;
        };

        MbusTopic(dds::domain::DomainParticipant &participant, dds::pub::Publisher &publisher,
                  dds::sub::Subscriber &subscriber, const std::string &qos_provider_uri,
                  const TopicConfig &options, ListenerCallback callback)
            : topic_name_(options.topic_name), rule_(options.rule), callback_(std::move(callback)),
              qos_provider_(qos_provider_uri, options.qos_name)
        {
            // Create and store the topic with QoS from QosProvider
            const auto topic_qos = qos_provider_.topic_qos();
            topic_ = dds::topic::Topic<T>(participant, topic_name(), topic_qos);

            // Create DataWriter and/or DataReader based on the topic rule
            if (owns_writer())
            {
                const auto writer_qos = qos_provider_.datawriter_qos();
                writer_ = dds::pub::DataWriter<T>(publisher, topic_, writer_qos);
            }
            if (owns_reader())
            {
                listener_ = std::make_unique<ListenerAdapter>(this);
                const auto reader_qos = qos_provider_.datareader_qos();
                reader_ = dds::sub::DataReader<T>(subscriber, topic_, reader_qos, listener_.get(),
                                                  dds::core::status::StatusMask::data_available());
            }
        }

        void notify_listener()
        {
            if (callback_)
            {
                try
                {
                    callback_(*this);
                }
                catch (const std::exception &exception)
                {
                    std::cerr << "listener callback failed for topic " << topic_name() << ": "
                              << exception.what() << std::endl;
                }
                catch (...)
                {
                    std::cerr << "listener callback failed for topic " << topic_name()
                              << ": unknown exception" << std::endl;
                }
            }
        }

        std::string topic_name_;
        TopicRule rule_;
        ListenerCallback callback_;
        std::unique_ptr<ListenerAdapter> listener_;
        dds::core::QosProvider qos_provider_;
        dds::topic::Topic<T> topic_ = dds::core::null;
        dds::pub::DataWriter<T> writer_ = dds::core::null;
        dds::sub::DataReader<T> reader_ = dds::core::null;

        friend class MbusContext;
    };
} // namespace mbus

#endif