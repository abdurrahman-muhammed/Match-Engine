#include "tcp_server.h"
#include <iostream>
#include <sstream>

namespace me
{
	TcpServer::TcpServer(short port) : acceptor_(io_, asio::ip::tcp::endpoint(asio::ip::tcp::v4(), port))
	{

	}

	void TcpServer::start()
	{
		std::cout << "TCP Server starting on port " << acceptor_.local_endpoint().port() << "...\n";

		engine_.start();
		do_accept();

		std::thread([this]
		{
			io_.run();
		}).detach();
	}

	void TcpServer::stop()
	{
		running_ = false;
		io_.stop();
		engine_.stop();
	}

	void TcpServer::do_accept()
	{
		auto socket = std::make_shared<asio::ip::tcp::socket>(io_);
		acceptor_.async_accept(*socket, [this, socket](std::error_code ec)
		{
			if (!ec)
			{
				std::cout << "Client connected.\n";
				std::thread(&TcpServer::handle_client, this, socket).detach();
			}

			if (running_)
				do_accept();
		});
	}

	void TcpServer::handle_client(std::shared_ptr<asio::ip::tcp::socket> socket)
	{
		try
		{
			asio::streambuf buffer;

			while (running_)
			{
				asio::read_until(*socket, buffer, '\n');

				std::istream input(&buffer);
				std::string line;
				std::getline(input, line);

				if (!line.empty() && line.back() == '\r') 
				{
					line.pop_back();  
				}

				if (line.empty())
					continue;

				std::stringstream ss(line);
				std::string cmd;
				std::getline(ss, cmd, '|');

				if (cmd == "N")
				{
					std::string sid, side, type, sprice, sqty;
					std::getline(ss, sid, '|');
					std::getline(ss, side, '|');
					std::getline(ss, type, '|');
					std::getline(ss, sprice, '|');
					std::getline(ss, sqty, '|');

					Order o;
					o.id = std::stoull(sid);
					o.side = (side == "B") ? Side::Buy : Side::Sell;
					o.type = (type == "L") ? OrderType::Limit : OrderType::Market;
					o.price = std::stoll(sprice);
					o.qty = std::stoull(sqty);
					o.seq = o.id;

					EngineCommand ec;
					ec.type = EngineCommand::Type::NewOrder;
					ec.order = o;
					ec.cancel_id = 0;
					ec.socket = socket;

					engine_.submit(std::move(ec));
				}
				else if (cmd == "C")
				{
					std::string sid;
					std::getline(ss, sid, '|');

					EngineCommand ec;
					ec.type = EngineCommand::Type::Cancel;
					ec.order = Order{}; 
					ec.cancel_id = std::stoull(sid);
					ec.socket = socket;

					engine_.submit(std::move(ec));
				}
				else if (cmd == "SUB")
				{
					EngineCommand ec;
					ec.type = EngineCommand::Type::Subscribe;
					ec.order = Order{};  
					ec.cancel_id = 0;
					ec.socket = socket;

					engine_.submit(std::move(ec));
				}
				else
				{
					const char* reply = "FAIL\n";
					asio::write(*socket, asio::buffer(reply, 5));
				}
			}
		}
		catch (...)
		{
			std::cout << "Client disconnected.\n";
		}
	}
}