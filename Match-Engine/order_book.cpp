#include "order_book.h"

#include <algorithm> 
#include <iostream>

namespace me
{
    void OrderBook::match_buy(Order& incoming, std::vector<Trade>& trades)
    {
        while (incoming.qty > 0 && !asks_.empty())
        {
            auto best_ask_it = asks_.begin();     
            Price best_ask_px = best_ask_it->first;

            if (incoming.type == OrderType::Limit && best_ask_px > incoming.price)
                break;

            Level& level = best_ask_it->second;

            while (incoming.qty > 0 && !level.empty())
            {
                Order& resting = level.front();

                Quantity traded_qty = std::min(incoming.qty, resting.qty);
                trades.push_back(Trade{
                    resting.id,
                    incoming.id,
                    resting.price,
                    traded_qty
                    });

                incoming.qty -= traded_qty;
                resting.qty -= traded_qty;

                if (resting.qty == 0)
                {
                    index_.erase(resting.id);
                    level.pop_front();
                }
                else
                {
                    break;
                }
            }

            if (level.empty())
            {
                asks_.erase(best_ask_it);
            }

            if (incoming.qty == 0)
                break;
        }
    }

    void OrderBook::match_sell(Order& incoming, std::vector<Trade>& trades)
    {
        while (incoming.qty > 0 && !bids_.empty())
        {
            auto best_bid_it = bids_.begin();   
            Price best_bid_px = best_bid_it->first;

            if (incoming.type == OrderType::Limit && best_bid_px < incoming.price)
                break;

            Level& level = best_bid_it->second;

            while (incoming.qty > 0 && !level.empty())
            {
                Order& resting = level.front();

                Quantity traded_qty = std::min(incoming.qty, resting.qty);
                trades.push_back(Trade{
                    resting.id,
                    incoming.id,
                    resting.price,
                    traded_qty
                    });

                incoming.qty -= traded_qty;
                resting.qty -= traded_qty;

                if (resting.qty == 0)
                {
                    index_.erase(resting.id);
                    level.pop_front();
                }
                else
                {
                    break;
                }
            }

            if (level.empty())
            {
                bids_.erase(best_bid_it);
            }

            if (incoming.qty == 0)
                break;
        }
    }

    void OrderBook::rest_order(const Order& incoming)
    {
        if (incoming.side == Side::Buy)
        {
            Level& level = bids_[incoming.price];
            level.push_back(incoming);

            index_[incoming.id] = OrderRef{
                Side::Buy,
                incoming.price
            };
        }
        else // Side::Sell
        {
            Level& level = asks_[incoming.price];
            level.push_back(incoming);

            index_[incoming.id] = OrderRef{
                Side::Sell,
                incoming.price
            };
        }
    }

    std::vector<Trade> OrderBook::add_order(const Order& order)
    {
        std::vector<Trade> trades;

        if (index_.find(order.id) != index_.end()) {
            std::cerr << "Duplicate order id " << order.id << " – ignoring\n";
            return trades;
        }

        total_orders_++;  

        Order incoming = order;

        if (incoming.side == Side::Buy) {
            match_buy(incoming, trades);
        }
        else {
            match_sell(incoming, trades);
        }

        if (incoming.qty > 0 && incoming.type == OrderType::Limit) {
            rest_order(incoming);
        }

        total_trades_ += static_cast<std::uint64_t>(trades.size());
        for (const auto& t : trades) {
            total_volume_ += static_cast<std::uint64_t>(t.qty);
        }

        return trades;
    }

    bool OrderBook::cancel_order(OrderId id)
    {
        auto it = index_.find(id);
        if (it == index_.end())
            return false;

        OrderRef ref = it->second;
        index_.erase(it);

        if (ref.side == Side::Buy)
        {
            auto map_it = bids_.find(ref.price);
            if (map_it == bids_.end())
                return false;

            Level& level = map_it->second;

            for (auto dit = level.begin(); dit != level.end(); ++dit)
            {
                if (dit->id == id)
                {
                    level.erase(dit);
                    break;
                }
            }

            if (level.empty())
                bids_.erase(map_it);
        }
        else
        {
            auto map_it = asks_.find(ref.price);
            if (map_it == asks_.end())
                return false;

            Level& level = map_it->second;

            for (auto dit = level.begin(); dit != level.end(); ++dit)
            {
                if (dit->id == id)
                {
                    level.erase(dit);
                    break;
                }
            }

            if (level.empty())
                asks_.erase(map_it);
        }

        total_cancels_++;

        return true;
    }

    std::optional<Price> OrderBook::best_bid() const
    {
        if (bids_.empty())
            return std::nullopt;
        return bids_.begin()->first;
    }

    std::optional<Price> OrderBook::best_ask() const
    {
        if (asks_.empty())
            return std::nullopt;
        return asks_.begin()->first;
    }

    std::optional<std::pair<Price, Quantity>> OrderBook::best_bid_level() const 
    {
        if (bids_.empty())
            return std::nullopt;

        auto it = bids_.begin();
        Price px = it->first;
        const Level& level = it->second;

        Quantity total = 0;
        for (const auto& o : level)
            total += o.qty;

        return std::make_pair(px, total);
    }

    std::optional<std::pair<Price, Quantity>> OrderBook::best_ask_level() const
    {
        if (asks_.empty())
            return std::nullopt;

        auto it = asks_.begin(); // lowest ask
        Price px = it->first;
        const Level& level = it->second;

        Quantity total = 0;
        for (const auto& o : level)
            total += o.qty;

        return std::make_pair(px, total);
    }

    void OrderBook::print_book() const
    {
        std::cout << "=== ORDER BOOK ===\n";

        std::cout << "BIDS:\n";
        for (const auto& [price, level] : bids_)
        {
            Quantity total_qty = 0;
            for (const auto& o : level)
                total_qty += o.qty;

            std::cout << "  " << price << " x " << total_qty << "\n";
        }

        std::cout << "ASKS:\n";
        for (const auto& [price, level] : asks_)
        {
            Quantity total_qty = 0;
            for (const auto& o : level)
                total_qty += o.qty;

            std::cout << "  " << price << " x " << total_qty << "\n";
        }

        std::cout << "==================\n";
    }

    void OrderBook::print_stats() const
    {
        std::cout << "=== ORDER BOOK STATS ===\n";
        std::cout << "Total orders  : " << total_orders_ << "\n";
        std::cout << "Total trades  : " << total_trades_ << "\n";
        std::cout << "Total volume  : " << total_volume_ << "\n";
        std::cout << "Total cancels : " << total_cancels_ << "\n";
        std::cout << "========================\n";
    }
}
