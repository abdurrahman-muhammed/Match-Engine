#pragma once
#include <thread>
#include <memory>
#include <atomic>
#include <string>
#include <fstream>
#include <vector>
#include <mutex>

#include <asio.hpp>
#include "order_book.h"
#include "concurrentqueue.h"  

namespace me
{
	struct EngineCommand
	{
		enum class Type{ NewOrder, Cancel, Subscribe, Shutdown};

		Type type;

		Order order;
		OrderId cancel_id{};

		std::shared_ptr<asio::ip::tcp::socket> socket;
	};

	class MatchingEngine
	{
	public:
		MatchingEngine();
		~MatchingEngine();

		void start();
		void stop();

		void submit(EngineCommand cmd);

	private:
		void run();

		void broadcast(const std::string& msg, const std::shared_ptr<asio::ip::tcp::socket>& origin);

		OrderBook book_;

		moodycamel::ConcurrentQueue<EngineCommand> queue_;

		std::atomic<bool> running_{ false };
		std::thread worker_;

		std::mutex subs_mutex_;
		std::vector<std::weak_ptr<asio::ip::tcp::socket>> subscribers_;
	};
}
