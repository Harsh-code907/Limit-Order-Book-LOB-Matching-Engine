#include "order_book.hpp"

#include <cmath>
#include <stdexcept>

namespace lob {

std::vector<Trade> OrderBook::submit(const OrderRequest& request) {
    if (request.side != Side::Buy && request.side != Side::Sell) {
        throw std::invalid_argument("order side is invalid");
    }
    if (request.type != OrderType::Limit && request.type != OrderType::Market) {
        throw std::invalid_argument("order type is invalid");
    }
    if (request.quantity == 0) {
        throw std::invalid_argument("order quantity must be greater than zero");
    }
    if (request.type == OrderType::Limit &&
        (!std::isfinite(request.price) || request.price <= 0.0)) {
        throw std::invalid_argument("limit price must be finite and greater than zero");
    }
    if (locations_.find(request.order_id) != locations_.end()) {
        throw std::invalid_argument("order_id is already active");
    }

    std::vector<Trade> trades;
    std::uint64_t remaining = request.quantity;

    // Keep taking the best opposite-side order while the incoming order can trade.
    while (remaining > 0) {
        if (request.type == OrderType::Limit &&
            !is_marketable(request.side, request.price)) {
            break;
        }

        if (request.side == Side::Buy) {
            if (asks_.empty()) {
                break;
            }
            auto level = asks_.begin();
            discard_inactive_ask_front(level);
            if (asks_.empty()) {
                break;
            }
            level = asks_.begin();
            if (request.type == OrderType::Limit && level->first > request.price) {
                break;
            }

            Order& resting = level->second.orders.front();
            const std::uint64_t traded = remaining < resting.remaining
                                             ? remaining
                                             : resting.remaining;
            // A trade happens at the resting order's price.
            trades.push_back({request.order_id, resting.order_id, level->first, traded});
            remaining -= traded;
            resting.remaining -= traded;

            auto location = locations_.find(resting.order_id);
            location->second.remaining = resting.remaining;
            if (resting.remaining == 0) {
                resting.active = false;
                locations_.erase(location);
                level->second.orders.pop_front();
                --level->second.active_count;
                --active_order_count_;
                if (level->second.orders.empty()) {
                    asks_.erase(level);
                }
            }
        } else {
            if (bids_.empty()) {
                break;
            }
            auto level = bids_.begin();
            discard_inactive_bid_front(level);
            if (bids_.empty()) {
                break;
            }
            level = bids_.begin();
            if (request.type == OrderType::Limit && level->first < request.price) {
                break;
            }

            Order& resting = level->second.orders.front();
            const std::uint64_t traded = remaining < resting.remaining
                                             ? remaining
                                             : resting.remaining;
            // A trade happens at the resting order's price.
            trades.push_back({resting.order_id, request.order_id, level->first, traded});
            remaining -= traded;
            resting.remaining -= traded;

            auto location = locations_.find(resting.order_id);
            location->second.remaining = resting.remaining;
            if (resting.remaining == 0) {
                resting.active = false;
                locations_.erase(location);
                level->second.orders.pop_front();
                --level->second.active_count;
                --active_order_count_;
                if (level->second.orders.empty()) {
                    bids_.erase(level);
                }
            }
        }
    }

    if (request.type == OrderType::Limit && remaining > 0) {
        rest_order(request, remaining);
    }
    return trades;
}

bool OrderBook::cancel(std::uint64_t order_id) {
    const auto location = locations_.find(order_id);
    if (location == locations_.end() || !location->second.active) {
        return false;
    }

    OrderLocation& entry = location->second;
    // Leave a cancelled order in the deque; matching skips it later.
    entry.active = false;
    entry.order->active = false;
    if (entry.side == Side::Buy) {
        --entry.bid_level->second.active_count;
        if (entry.bid_level->second.active_count == 0) {
            bids_.erase(entry.bid_level);
        }
    } else {
        --entry.ask_level->second.active_count;
        if (entry.ask_level->second.active_count == 0) {
            asks_.erase(entry.ask_level);
        }
    }
    locations_.erase(location);
    --active_order_count_;
    return true;
}

std::experimental::optional<double> OrderBook::get_best_bid() const {
    if (bids_.empty()) {
        return std::experimental::nullopt;
    }
    return bids_.begin()->first;
}

std::experimental::optional<double> OrderBook::get_best_ask() const {
    if (asks_.empty()) {
        return std::experimental::nullopt;
    }
    return asks_.begin()->first;
}

std::experimental::optional<double> OrderBook::get_spread() const {
    const auto bid = get_best_bid();
    const auto ask = get_best_ask();
    if (!bid || !ask) {
        return std::experimental::nullopt;
    }
    return *ask - *bid;
}

std::size_t OrderBook::active_order_count() const noexcept {
    return active_order_count_;
}

bool OrderBook::is_marketable(Side incoming_side, double limit_price) const {
    if (incoming_side == Side::Buy) {
        return !asks_.empty() && asks_.begin()->first <= limit_price;
    }
    return !bids_.empty() && bids_.begin()->first >= limit_price;
}

void OrderBook::rest_order(const OrderRequest& request, std::uint64_t remaining) {
    OrderQueue* queue;
    BidLevels::iterator bid_level;
    AskLevels::iterator ask_level;
    if (request.side == Side::Buy) {
        bid_level = bids_.emplace(request.price, OrderQueue()).first;
        queue = &bid_level->second;
    } else {
        ask_level = asks_.emplace(request.price, OrderQueue()).first;
        queue = &ask_level->second;
    }

    // Adding at the back keeps earlier orders first at this price.
    queue->orders.push_back({request.order_id, request.side, remaining, true});
    Order* order = &queue->orders.back();
    ++queue->active_count;
    ++active_order_count_;
    locations_.emplace(request.order_id,
                       OrderLocation{request.side, request.price, remaining, true, order,
                                     bid_level, ask_level});
}

void OrderBook::discard_inactive_bid_front(BidLevels::iterator level) {
    while (!level->second.orders.empty() && !level->second.orders.front().active) {
        level->second.orders.pop_front();
    }
    if (level->second.orders.empty()) {
        bids_.erase(level);
    }
}

void OrderBook::discard_inactive_ask_front(AskLevels::iterator level) {
    while (!level->second.orders.empty() && !level->second.orders.front().active) {
        level->second.orders.pop_front();
    }
    if (level->second.orders.empty()) {
        asks_.erase(level);
    }
}

} // namespace lob
