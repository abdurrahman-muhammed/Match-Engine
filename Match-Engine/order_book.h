#pragma once
#include "types.h"
#include <vector>
#include <optional>
#include <map>
#include <deque>
#include <unordered_map>
#include <functional> 
#include <utility>

namespace me
{
    class OrderBook
    {
    public:
        std::vector<Trade> add_order(const Order& order);
        bool cancel_order(OrderId id);

        std::optional<Price> best_bid() const;
        std::optional<Price> best_ask() const;

        void print_book() const;

        void print_stats() const;

        std::uint64_t total_orders()   const { return total_orders_; }
        std::uint64_t total_trades()   const { return total_trades_; }
        std::uint64_t total_volume()   const { return total_volume_; }
        std::uint64_t total_cancels()  const { return total_cancels_; }

        std::optional<std::pair<Price, Quantity>> best_bid_level() const;
        std::optional<std::pair<Price, Quantity>> best_ask_level() const;

    private:
        using Level = std::deque<Order>;
        using BidMap = std::map<Price, Level, std::greater<Price>>;
        using AskMap = std::map<Price, Level>;

        struct OrderRef
        {
            Side  side;
            Price price;
        };

        void match_buy(Order& incoming, std::vector<Trade>& trades);
        void match_sell(Order& incoming, std::vector<Trade>& trades);
        void rest_order(const Order& incoming);

        BidMap bids_;
        AskMap asks_;
        std::unordered_map<OrderId, OrderRef> index_;

        std::uint64_t total_orders_ = 0;
        std::uint64_t total_trades_ = 0;
        std::uint64_t total_volume_ = 0;  
        std::uint64_t total_cancels_ = 0;
    };
}
