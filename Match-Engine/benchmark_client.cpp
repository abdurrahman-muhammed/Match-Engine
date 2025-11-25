#include "benchmark_client.h"

#include <asio.hpp>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <thread>
#include <vector>

namespace me
{
	void run_tcp_benchmark(std::size_t num_clients, std::size_t orders_per_client)
	{
		using clock = std::chrono::high_resolution_clock;

		std::atomic<std::uint64_t> id_counter{ 1 };
		std::atomic<std::uint64_t> total_trades{ 0 };

		const std::size_t total_orders = num_clients * orders_per_client;

		auto start = clock::now();

		std::vector<std::thread> threads;
		threads.reserve(num_clients);
		
		for (std::size_t i = 0; i < num_clients; i++)
		{
			threads.emplace_back([&, i]()
				{
					try
					{
						asio::io_context io;
						asio::ip::tcp::socket socket(io);
						asio::ip::tcp::resolver resolver(io);

						auto endpoints = resolver.resolve("127.0.0.1", "5000");
						asio::connect(socket, endpoints);

						std::mt19937_64 rng(static_cast<std::uint64_t>(1234 + i));
						std::uniform_int_distribution<int> side_dist(0, 1);
						std::uniform_int_distribution<int> price_dist(95, 105);
						std::uniform_int_distribution<int> qty_dist(1, 10);

						asio::streambuf buffer;

						for (std::size_t n = 0; n < orders_per_client; ++n)
						{
							std::uint64_t id = id_counter.fetch_add(1, std::memory_order_relaxed);

							char side_char = (side_dist(rng) == 0) ? 'B' : 'S';
							int price = price_dist(rng);
							int qty = qty_dist(rng);

							std::string line = "N|" +
								std::to_string(id) + "|" +
								side_char + "|L|" +
								std::to_string(price) + "|" +
								std::to_string(qty) + "\n";

							asio::write(socket, asio::buffer(line.data(), line.size()));

							while (true)
							{
								asio::read_until(socket, buffer, '\n');

								std::istream is(&buffer);
								std::string resp;
								std::getline(is, resp);

								if (resp.empty())
									continue;

								if (resp.rfind("T|", 0) == 0)
								{
									total_trades.fetch_add(1, std::memory_order_relaxed);
									continue;
								}

								break;
							}
						}

						socket.close();
					}
					catch (const std::exception& ex)
					{
						std::cerr << "Benchmark client thread error: " << ex.what() << "\n";
					}
				});
		}

		for (auto& t : threads)
			t.join();

		auto end = clock::now();
		auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

		if (ms == 0) ms = 1;

		double seconds = ms / 1000.0;
		double orders_sec = static_cast<double>(total_orders) / seconds;
		double trades_sec = static_cast<double>(total_trades.load()) / seconds;

		std::cout << "=== TCP Benchmark ===\n";
		std::cout << "Clients           : " << num_clients << "\n";
		std::cout << "Orders per client : " << orders_per_client << "\n";
		std::cout << "Total orders      : " << total_orders << "\n";
		std::cout << "Total trades      : " << total_trades.load() << "\n";
		std::cout << "Elapsed           : " << ms << " ms\n";
		std::cout << "Orders / second   : " << orders_sec << "\n";
		std::cout << "Trades / second   : " << trades_sec << "\n";
		std::cout << "=====================\n";
	}
}