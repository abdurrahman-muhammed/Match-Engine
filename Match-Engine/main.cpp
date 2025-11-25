#include "order_book.h"
#include "tcp_server.h"
#include "benchmark_client.h"

#include <iostream>
#include <sstream>


void run_basic_tests();
void run_benchmark(std::size_t num_orders);

using namespace me;

int main(int argc, char* argv[])
{
	if (argc > 1 && std::string(argv[1]) == "bench")
	{
		std::size_t clients = 4;
		std::size_t orders_per_client = 25000;

		if (argc > 2) clients = std::stoull(argv[2]);
		if (argc > 3) orders_per_client = std::stoull(argv[3]);

		std::cout << "Running TCP benchmark: "
			<< clients << " clients, "
			<< orders_per_client << " orders/client\n";

		me::run_tcp_benchmark(clients, orders_per_client);
		return 0;
	}

	me::TcpServer server(5000);
	server.start();

	std::cout << "Server running. Press ENTER to stop.\n";
	std::cin.get();

	server.stop();
	return 0;
}