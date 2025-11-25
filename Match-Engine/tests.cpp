#include <cassert>
#include <iostream>
#include <chrono>
#include <random>
#include "types.h"
#include "order_book.h"


using namespace me;

void run_basic_tests()
{
    {
        // Scenario 1: simple crossing and cancel
        OrderBook book;
        std::uint64_t seq = 0;

        Order o1{ 1, Side::Buy, OrderType::Limit, 100, 10, ++seq };
        Order o2{ 2, Side::Sell, OrderType::Limit, 101, 5,  ++seq };
        Order o3{ 3, Side::Buy, OrderType::Limit, 101, 5,  ++seq };

        auto t1 = book.add_order(o1);
        assert(t1.empty());
        assert(book.best_bid().has_value() && book.best_bid().value() == 100);
        assert(!book.best_ask().has_value());

        auto t2 = book.add_order(o2);
        assert(t2.empty());
        assert(book.best_bid().has_value() && book.best_bid().value() == 100);
        assert(book.best_ask().has_value() && book.best_ask().value() == 101);

        auto t3 = book.add_order(o3);
        assert(t3.size() == 1);
        assert(t3[0].price == 101);
        assert(t3[0].qty == 5);
        // After trade: bid 100 x 10 remains, asks empty
        assert(book.best_bid().has_value() && book.best_bid().value() == 100);
        assert(!book.best_ask().has_value());

        bool cancelled = book.cancel_order(1);
        assert(cancelled);
        assert(!book.best_bid().has_value());
        assert(!book.best_ask().has_value());
    }

    {
        // Scenario 2: partial fill where incoming BUY is larger
        OrderBook book;
        std::uint64_t seq = 0;

        Order s1{ 10, Side::Sell, OrderType::Limit, 100, 5, ++seq }; // resting ask
        Order b1{ 11, Side::Buy,  OrderType::Limit, 100, 10, ++seq }; // incoming buy

        auto t1 = book.add_order(s1);
        assert(t1.empty());
        assert(book.best_ask().has_value() && book.best_ask().value() == 100);
        assert(!book.best_bid().has_value());

        auto t2 = book.add_order(b1);
        assert(t2.size() == 1);
        assert(t2[0].price == 100);
        assert(t2[0].qty == 5);

        // Ask should be gone, and remaining 5 qty should rest as bid at 100
        assert(book.best_ask() == std::nullopt);
        assert(book.best_bid().has_value() && book.best_bid().value() == 100);

        // Verify remaining bid actually trades
        Order s2{ 12, Side::Sell, OrderType::Limit, 100, 5, ++seq };
        auto t3 = book.add_order(s2);
        assert(t3.size() == 1);
        assert(t3[0].qty == 5);
        assert(!book.best_bid().has_value());
        assert(!book.best_ask().has_value());
    }

    {
        // Scenario 3: MARKET BUY eats through asks until book empty
        OrderBook book;
        std::uint64_t seq = 0;

        Order s1{ 20, Side::Sell, OrderType::Limit, 100, 5, ++seq };
        Order s2{ 21, Side::Sell, OrderType::Limit, 101, 5, ++seq };
        Order mb{ 22, Side::Buy,  OrderType::Market, 0,   8, ++seq }; // market buy 8

        book.add_order(s1);
        book.add_order(s2);

        assert(book.best_ask().has_value() && book.best_ask().value() == 100);

        auto t = book.add_order(mb);

        // Should trade 5 @ 100, then 3 @ 101 → two trades
        assert(t.size() == 2);
        assert(t[0].price == 100 && t[0].qty == 5);
        assert(t[1].price == 101 && t[1].qty == 3);

        // Remaining asks: 2 @ 101
        assert(book.best_ask().has_value() && book.best_ask().value() == 101);
        assert(!book.best_bid().has_value());

    }

    {
        // Scenario 4: multi-level match across several ask levels
        OrderBook book;
        std::uint64_t seq = 0;

        // Resting asks at 100, 101, 102 (5 each)
        Order s1{ 30, Side::Sell, OrderType::Limit, 100, 5, ++seq };
        Order s2{ 31, Side::Sell, OrderType::Limit, 101, 5, ++seq };
        Order s3{ 32, Side::Sell, OrderType::Limit, 102, 5, ++seq };

        auto t_s1 = book.add_order(s1);
        auto t_s2 = book.add_order(s2);
        auto t_s3 = book.add_order(s3);

        // None of these should trade immediately
        assert(t_s1.empty());
        assert(t_s2.empty());
        assert(t_s3.empty());

        // Best ask should be the lowest price: 100
        assert(book.best_ask().has_value());
        assert(book.best_ask().value() == 100);
        assert(!book.best_bid().has_value());

        // Incoming BUY limit at 102 for quantity 12
        Order b{ 33, Side::Buy, OrderType::Limit, 102, 12, ++seq };
        auto trades = book.add_order(b);

        // We expect 3 trades: 5 @ 100, 5 @ 101, 2 @ 102
        assert(trades.size() == 3);

        // Trade 1: resting s1 (id 30), incoming b (id 33), 5 @ 100
        assert(trades[0].resting_id == 30);
        assert(trades[0].incoming_id == 33);
        assert(trades[0].price == 100);
        assert(trades[0].qty == 5);

        // Trade 2: resting s2 (id 31), incoming b (id 33), 5 @ 101
        assert(trades[1].resting_id == 31);
        assert(trades[1].incoming_id == 33);
        assert(trades[1].price == 101);
        assert(trades[1].qty == 5);

        // Trade 3: partial against s3, 2 @ 102
        assert(trades[2].resting_id == 32);
        assert(trades[2].incoming_id == 33);
        assert(trades[2].price == 102);
        assert(trades[2].qty == 2);

        // After this:
        // - incoming BUY 33 is fully filled (12 = 5 + 5 + 2)
        // - s1 and s2 are fully consumed
        // - s3 has 3 remaining at 102
        assert(book.best_bid() == std::nullopt);
        assert(book.best_ask().has_value());
        assert(book.best_ask().value() == 102);

        // Now send a MARKET BUY for 3 to eat the remaining s3
        Order mb{ 34, Side::Buy, OrderType::Market, 0, 3, ++seq };
        auto trades2 = book.add_order(mb);

        // Should be exactly one trade: 3 @ 102 vs remaining s3
        assert(trades2.size() == 1);
        assert(trades2[0].resting_id == 32);
        assert(trades2[0].incoming_id == 34);
        assert(trades2[0].price == 102);
        assert(trades2[0].qty == 3);

        // Book should now be empty on both sides
        assert(book.best_bid() == std::nullopt);
        assert(book.best_ask() == std::nullopt);
    }

    {
        // Scenario 5: cancel an order in the middle of a price level
        OrderBook book;
        std::uint64_t seq = 0;

        // Three BUY orders at the same price 100
        Order b1{ 40, Side::Buy, OrderType::Limit, 100, 5, ++seq };
        Order b2{ 41, Side::Buy, OrderType::Limit, 100, 7, ++seq };
        Order b3{ 42, Side::Buy, OrderType::Limit, 100, 9, ++seq };

        auto t1 = book.add_order(b1);
        auto t2 = book.add_order(b2);
        auto t3 = book.add_order(b3);

        // No trades expected
        assert(t1.empty());
        assert(t2.empty());
        assert(t3.empty());

        // Best bid should be 100, total qty = 5 + 7 + 9 = 21
        assert(book.best_bid().has_value());
        assert(book.best_bid().value() == 100);
        assert(!book.best_ask().has_value());

        // Now cancel the middle order (b2, id 41)
        bool cancelled = book.cancel_order(41);
        assert(cancelled);

        // Best bid still 100
        assert(book.best_bid().has_value());
        assert(book.best_bid().value() == 100);

        // Check behaviour via trades: remaining at 100 should be 5 + 9 = 14
        // Send a SELL 100×20 to eat everything on that level.
        Order s1{ 43, Side::Sell, OrderType::Limit, 100, 20, ++seq };
        auto trades = book.add_order(s1);

        // Expect two trades (b1 then b3), FIFO with b2 gone.
        assert(trades.size() == 2);

        // First trade vs b1: 5 @ 100
        assert(trades[0].resting_id == 40);
        assert(trades[0].price == 100);
        assert(trades[0].qty == 5);

        // Second trade vs b3: 9 @ 100
        assert(trades[1].resting_id == 42);
        assert(trades[1].price == 100);
        assert(trades[1].qty == 9);

        // Total traded at 100 = 14, and book should now be empty on bid side
        assert(book.best_bid() == std::nullopt);
    }

    {
        // Scenario 6: MARKET SELL across multiple bid levels
        OrderBook book;
        std::uint64_t seq = 0;

        // Resting bids at 105, 104, 103
        Order b1{ 50, Side::Buy, OrderType::Limit, 105, 5, ++seq };
        Order b2{ 51, Side::Buy, OrderType::Limit, 104, 5, ++seq };
        Order b3{ 52, Side::Buy, OrderType::Limit, 103, 5, ++seq };

        book.add_order(b1);
        book.add_order(b2);
        book.add_order(b3);

        assert(book.best_bid().has_value());
        assert(book.best_bid().value() == 105);
        assert(!book.best_ask().has_value());

        // Incoming market SELL for 12
        Order ms{ 53, Side::Sell, OrderType::Market, 0, 12, ++seq };
        auto trades = book.add_order(ms);

        // Expected:
        // 5 @ 105 (vs b1), 5 @ 104 (vs b2), 2 @ 103 (partial vs b3)
        assert(trades.size() == 3);

        assert(trades[0].resting_id == 50);
        assert(trades[0].incoming_id == 53);
        assert(trades[0].price == 105);
        assert(trades[0].qty == 5);

        assert(trades[1].resting_id == 51);
        assert(trades[1].incoming_id == 53);
        assert(trades[1].price == 104);
        assert(trades[1].qty == 5);

        assert(trades[2].resting_id == 52);
        assert(trades[2].incoming_id == 53);
        assert(trades[2].price == 103);
        assert(trades[2].qty == 2);

        // Remaining on bid side: 3 @ 103
        assert(book.best_bid().has_value());
        assert(book.best_bid().value() == 103);
        assert(!book.best_ask().has_value());

        // Eat the remainder to prove it’s exactly 3
        Order mb{ 54, Side::Sell, OrderType::Market, 0, 3, ++seq };
        auto trades2 = book.add_order(mb);

        assert(trades2.size() == 1);
        assert(trades2[0].resting_id == 52);
        assert(trades2[0].incoming_id == 54);
        assert(trades2[0].price == 103);
        assert(trades2[0].qty == 3);

        assert(book.best_bid() == std::nullopt);
        assert(book.best_ask() == std::nullopt);
    }

    {
        // Scenario 7: partial fill where incoming SELL is larger than resting bid
        OrderBook book;
        std::uint64_t seq = 0;

        // Resting BUY at 200×5
        Order b1{ 60, Side::Buy, OrderType::Limit, 200, 5, ++seq };
        // Incoming SELL at 200×10
        Order s1{ 61, Side::Sell, OrderType::Limit, 200, 10, ++seq };

        auto t1 = book.add_order(b1);
        assert(t1.empty());
        assert(book.best_bid().has_value());
        assert(book.best_bid().value() == 200);
        assert(!book.best_ask().has_value());

        auto t2 = book.add_order(s1);

        // One trade: 5 @ 200
        assert(t2.size() == 1);
        assert(t2[0].resting_id == 60);
        assert(t2[0].incoming_id == 61);
        assert(t2[0].price == 200);
        assert(t2[0].qty == 5);

        // Remaining 5 from SELL should rest as ask at 200
        assert(book.best_bid() == std::nullopt);
        assert(book.best_ask().has_value());
        assert(book.best_ask().value() == 200);

        // Confirm remaining ask trades
        Order b2{ 62, Side::Buy, OrderType::Limit, 200, 5, ++seq };
        auto t3 = book.add_order(b2);

        assert(t3.size() == 1);
        assert(t3[0].qty == 5);
        assert(book.best_bid() == std::nullopt);
        assert(book.best_ask() == std::nullopt);
    }

    {
        // Scenario 8: cancel an order on the ASK side mid-level
        OrderBook book;
        std::uint64_t seq = 0;

        // Three SELL orders at same price 150
        Order s1{ 70, Side::Sell, OrderType::Limit, 150, 4, ++seq };
        Order s2{ 71, Side::Sell, OrderType::Limit, 150, 6, ++seq };
        Order s3{ 72, Side::Sell, OrderType::Limit, 150, 8, ++seq };

        book.add_order(s1);
        book.add_order(s2);
        book.add_order(s3);

        assert(book.best_ask().has_value());
        assert(book.best_ask().value() == 150);
        assert(!book.best_bid().has_value());

        // Cancel middle one (s2)
        bool cancelled = book.cancel_order(71);
        assert(cancelled);

        // Still best ask = 150
        assert(book.best_ask().has_value());
        assert(book.best_ask().value() == 150);

        // Total remaining at 150 should be 4 + 8 = 12
        // Send BUY 150×20 to consume everything at that level
        Order b{ 73, Side::Buy, OrderType::Limit, 150, 20, ++seq };
        auto trades = book.add_order(b);

        // Expect two trades: s1 then s3, FIFO with s2 gone
        assert(trades.size() == 2);

        assert(trades[0].resting_id == 70);
        assert(trades[0].price == 150);
        assert(trades[0].qty == 4);

        assert(trades[1].resting_id == 72);
        assert(trades[1].price == 150);
        assert(trades[1].qty == 8);

        assert(book.best_ask() == std::nullopt);
        // b still has leftover, but since price is exactly 150 and no more asks, nothing else rests at higher price
    }


    std::cout << "All basic tests passed.\n";
}

void run_benchmark(std::size_t num_orders)
{
    OrderBook book;
    std::uint64_t seq = 0;

    std::mt19937_64 rng(123456); // fixed seed for reproducibility
    std::uniform_int_distribution<int> side_dist(0, 1);        // 0 = Buy, 1 = Sell
    std::uniform_int_distribution<int> type_dist(0, 9);        // 0-7 limit, 8-9 market (20% market)
    std::uniform_int_distribution<int> price_dist(90, 110);    // arbitrary range
    std::uniform_int_distribution<int> qty_dist(1, 10);

    using clock = std::chrono::high_resolution_clock;
    auto start = clock::now();

    for (std::size_t i = 0; i < num_orders; ++i)
    {
        Order o{};
        o.id = static_cast<OrderId>(i + 1);
        o.side = (side_dist(rng) == 0) ? Side::Buy : Side::Sell;

        int t = type_dist(rng);
        o.type = (t < 8) ? OrderType::Limit : OrderType::Market;
        o.price = static_cast<Price>(price_dist(rng));
        o.qty = static_cast<Quantity>(qty_dist(rng));
        o.seq = ++seq;

        book.add_order(o);
    }

    auto end = clock::now();
    auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();

    std::cout << "Processed " << num_orders << " orders in " << ms << " ms\n";
    book.print_stats();
}
