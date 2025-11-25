#pragma once
#include <asio.hpp>
#include <thread>
#include <memory>
#include <string>
#include <vector>

#include "matching_engine.h"

namespace me
{
    class TcpServer
    {
    public:
        TcpServer(short port);

        void start();
        void stop();

    private:
        void do_accept();
        void handle_client(std::shared_ptr<asio::ip::tcp::socket> socket);

        asio::io_context io_;
        asio::ip::tcp::acceptor acceptor_;

        MatchingEngine engine_;

        bool running_ = true;
    };
}

