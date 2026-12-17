#pragma once

#include <cstdint>
#include <cstddef>
#include <deque>
#include <functional>
#include <map>
#include <experimental/optional>
#include <unordered_map>
#include <vector>

namespace lob {

enum class Side {
    Buy,
    Sell
};

enum class OrderType {
    Limit,
    Market
};

struct Trade {
    std::uint64_t buy_order_id;
    std::uint64_t sell_order_id;
    double price;
    std::uint64_t quantity;
};

struct OrderRequest {
    std::uint64_t order_id;
    Side side;
    OrderType type;
    double price;
    std::uint64_t quantity;
};

class OrderBook {
public:
    OrderBook() = default;
    OrderBook(const OrderBook&) = delete;
    OrderBook& operator=(const OrderBook&) = delete;
    OrderBook(OrderBook&&) = delete;
    OrderBook& operator=(OrderBook&&) = delete;

    std::vector<Trade> submit(const OrderRequest& request);
    bool cancel(std::uint64_t order_id);

    std::experimental::optional<double> get_best_bid() const;
    std::experimental::optional<double> get_best_ask() const;
    std::experimental::optional<double> get_spread() const;
    std::size_t active_order_count() const noexcept;

private:
    struct Order {
        std::uint64_t order_id;
        Side side;
        std::uint64_t remaining;
        bool active;
    };

    struct OrderQueue {
        std::deque<Order> orders;
        std::size_t active_count = 0;
    };

    using BidLevels = std::map<double, OrderQueue, std::greater<double>>;
    using AskLevels = std::map<double, OrderQueue, std::less<double>>;

    // These pointers and iterators refer to the price levels above. They make
    // cancellation quick, but mean the book cannot safely be copied or moved.
    struct OrderLocation {
        Side side;
        double price;
        std::uint64_t remaining;
        bool active;
        Order* order;
        BidLevels::iterator bid_level;
        AskLevels::iterator ask_level;
    };

    BidLevels bids_;
    AskLevels asks_;
    std::unordered_map<std::uint64_t, OrderLocation> locations_;
    std::size_t active_order_count_ = 0;

    bool is_marketable(Side incoming_side, double limit_price) const;
    void rest_order(const OrderRequest& request, std::uint64_t remaining);
    void discard_inactive_bid_front(BidLevels::iterator level);
    void discard_inactive_ask_front(AskLevels::iterator level);
};

} // namespace lob
