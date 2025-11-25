#pragma once
#include <cstdint>
#include <string>

namespace me 
{

	using OrderId = std::uint64_t;
	using Quantity = std::uint64_t;
	using Price = std::int64_t;

	enum class Side
	{
		Buy,
		Sell
	};

	enum class OrderType
	{
		Limit,
		Market
	};

	struct Order
	{
		OrderId id;
		Side side;
		OrderType type;
		Price price;
		Quantity qty;
		std::uint64_t seq;
	};

	struct Trade
	{
		OrderId resting_id;
		OrderId incoming_id;
		Price price;
		Quantity qty;
	};

}
