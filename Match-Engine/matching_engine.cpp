#include "matching_engine.h"
#include <iostream>
#include <cstring>

namespace me
{
	MatchingEngine::MatchingEngine() = default;

	MatchingEngine::~MatchingEngine()
	{
		stop();
	}

	void MatchingEngine::start()
	{
		bool expected = false;
		if (!running_.compare_exchange_strong(expected, true))
			return;

		worker_ = std::thread(&MatchingEngine::run, this);
	}

	void MatchingEngine::stop()
	{
		bool expected = true;
		if (!running_.compare_exchange_strong(expected, false))
			return;

		EngineCommand shutdownCmd;
		shutdownCmd.type = EngineCommand::Type::Shutdown;
		queue_.enqueue(std::move(shutdownCmd));

		if (worker_.joinable())
			worker_.join();
	}

	void MatchingEngine::submit(EngineCommand cmd)
	{
		queue_.enqueue(std::move(cmd));
	}

    void MatchingEngine::run()
    {
        while (running_.load(std::memory_order_relaxed))
        {
            EngineCommand cmd;

            if (!queue_.try_dequeue(cmd))
            {
                std::this_thread::yield();
                continue;
            }

            if (cmd.type == EngineCommand::Type::Shutdown)
                break;

            try
            {
                if (cmd.type == EngineCommand::Type::Subscribe)
                {
                    if (cmd.socket && cmd.socket->is_open())
                    {
                        {
                            std::lock_guard<std::mutex> lock(subs_mutex_);
                            subscribers_.push_back(cmd.socket);
                        }

                        const char* reply = "OK\n";
                        asio::write(*cmd.socket, asio::buffer(reply, 3));
                    }
                    continue;
                }

                if (!cmd.socket || !cmd.socket->is_open())
                {
                    continue;
                }

                if (cmd.type == EngineCommand::Type::NewOrder)
                {
                    auto trades = book_.add_order(cmd.order);

                    for (auto& t : trades)
                    {
                        std::string out =
                            "T|" + std::to_string(t.incoming_id) + "|" +
                            std::to_string(t.resting_id) + "|" +
                            std::to_string(t.price) + "|" +
                            std::to_string(t.qty) + "\n";

                        asio::write(*cmd.socket, asio::buffer(out.data(), out.size()));

                        broadcast(out, cmd.socket);
                    }

                    auto bb = book_.best_bid_level();
                    auto ba = book_.best_ask_level();

                    std::string bbo_msg = "BBO|";

                    if (bb.has_value())
                    {
                        bbo_msg += std::to_string(bb->first) + "|" + std::to_string(bb->second) + "|";
                    }
                    else
                    {
                        bbo_msg += "-1|0|";
                    }

                    if (ba.has_value())
                    {
                        bbo_msg += std::to_string(ba->first) + "|" + std::to_string(ba->second) + "\n";
                    }
                    else
                    {
                        bbo_msg += "-1|0\n";
                    }

                    broadcast(bbo_msg, nullptr);

                    const char* reply = "OK\n";
                    asio::write(*cmd.socket, asio::buffer(reply, 3));
                }
                else if (cmd.type == EngineCommand::Type::Cancel)
                {
                    bool ok = book_.cancel_order(cmd.cancel_id);

                    const char* reply = ok ? "OK\n" : "FAIL\n";
                    std::size_t len = std::strlen(reply);
                    asio::write(*cmd.socket, asio::buffer(reply, len));

                    auto bb = book_.best_bid_level();
                    auto ba = book_.best_ask_level();

                    std::string bbo_msg = "BBO|";

                    if (bb.has_value())
                    {
                        bbo_msg += std::to_string(bb->first) + "|" + std::to_string(bb->second) + "|";
                    }
                    else
                    {
                        bbo_msg += "-1|0|";
                    }

                    if (ba.has_value())
                    {
                        bbo_msg += std::to_string(ba->first) + "|" + std::to_string(ba->second) + "\n";
                    }
                    else
                    {
                        bbo_msg += "-1|0\n";
                    }

                    broadcast(bbo_msg, nullptr);
                }
            }
            catch (const std::exception& ex)
            {
                std::cerr << "Engine error: " << ex.what() << "\n";
            }
        }
    }

	void MatchingEngine::broadcast(const std::string& msg, const std::shared_ptr<asio::ip::tcp::socket>& origin)
	{
		std::lock_guard<std::mutex> lock(subs_mutex_);

		for (auto it = subscribers_.begin(); it != subscribers_.end();)
		{
			if (auto s = it->lock())
			{
				if (!s->is_open())
				{
					it = subscribers_.erase(it);
					continue;
				}

				if (origin && s.get() == origin.get())
				{
					++it;
					continue;
				}

				try
				{
					asio::write(*s, asio::buffer(msg.data(), msg.size()));
				}
				catch (...)
				{
					it = subscribers_.erase(it);
					continue;
				}

				++it;
			}
			else
			{
				it = subscribers_.erase(it);
			}
		}
	}
}