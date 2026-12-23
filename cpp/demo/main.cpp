#include "control_dds_prot.hpp"

#include <atomic>
#include <chrono>
#include <csignal>
#include <exception>
#include <iostream>
#include <string>
#include <thread>

void publisher_loop()
{
    using namespace std::chrono_literals;

    printf("publisher_loop\r\n");
    while (1)
    {
        printf("write\r\n");
        control_dds_write_control_test();
        std::this_thread::sleep_for(1s);
        control_dds_write_debug_test();
        std::this_thread::sleep_for(1s);
    }
}

void subscriber_loop()
{
    using namespace std::chrono_literals;

    while (1) {
            // control_dds_read_control_cdr();
            control_dds_read_control();
            std::this_thread::sleep_for(10ms);
    }
}

int main(int argc, char *argv[])
{
        control_dds_init();

        std::thread publisher_thread(publisher_loop);
        std::thread subscriber_thread(subscriber_loop);

        publisher_thread.join();
        subscriber_thread.join();
        return 0;
}