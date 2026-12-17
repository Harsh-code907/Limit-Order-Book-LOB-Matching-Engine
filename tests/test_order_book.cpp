#include "order_book.hpp"

#include <cassert>
#include <cmath>
#include <iostream>
#include <type_traits>

namespace {

static_assert(!std::is_copy_constructible<lob::OrderBook>::value,
              "OrderBook must not be copy constructible");
static_assert(!std::is_copy_assignable<lob::OrderBook>::value,
              "OrderBook must not be copy assignable");
static_assert(!std::is_move_constructible<lob::OrderBook>::value,
              "OrderBook must not be move constructible");
static_assert(!std::is_move_assignable<lob::OrderBook>::value,
              "OrderBook must not be move assignable");

void test_fifo_priority() {
    lob::OrderBook book;
    book.submit({1, lob::Side::Sell, lob::OrderType::Limit, 101.0, 5});
    book.submit({2, lob::Side::Sell, lob::OrderType::Limit, 101.0, 3});

    const auto trades = book.submit({3, lob::Side::Buy, lob::OrderType::Market, 0.0, 6});
    assert(trades.size() == 2);
    assert(trades[0].sell_order_id == 1 && trades[0].quantity == 5);
    assert(trades[1].sell_order_id == 2 && trades[1].quantity == 1);
}

void test_partial_fill_and_resting_remainder() {
    lob::OrderBook book;
    book.submit({10, lob::Side::Sell, lob::OrderType::Limit, 100.0, 4});

    const auto trades = book.submit({11, lob::Side::Buy, lob::OrderType::Limit, 100.0, 7});
    assert(trades.size() == 1 && trades[0].quantity == 4);
    assert(!book.get_best_ask());
    assert(book.get_best_bid() == 100.0);
    assert(book.active_order_count() == 1);
}

void test_level_exhaustion_after_cancellations() {
    lob::OrderBook book;
    book.submit({20, lob::Side::Buy, lob::OrderType::Limit, 99.0, 2});
    book.submit({21, lob::Side::Buy, lob::OrderType::Limit, 99.0, 3});
    book.submit({22, lob::Side::Buy, lob::OrderType::Limit, 98.0, 1});

    assert(book.cancel(20));
    assert(book.get_best_bid() == 99.0);
    assert(book.cancel(21));
    assert(book.get_best_bid() == 98.0);
    assert(!book.cancel(21));
}

void test_market_sweep() {
    lob::OrderBook book;
    book.submit({30, lob::Side::Sell, lob::OrderType::Limit, 100.0, 2});
    book.submit({31, lob::Side::Sell, lob::OrderType::Limit, 101.0, 3});
    book.submit({32, lob::Side::Sell, lob::OrderType::Limit, 102.0, 4});

    const auto trades = book.submit({33, lob::Side::Buy, lob::OrderType::Market, 0.0, 8});
    assert(trades.size() == 3);
    assert(trades[0].price == 100.0 && trades[0].quantity == 2);
    assert(trades[1].price == 101.0 && trades[1].quantity == 3);
    assert(trades[2].price == 102.0 && trades[2].quantity == 3);
    assert(book.get_best_ask() == 102.0);
}

void test_spread_updates() {
    lob::OrderBook book;
    assert(!book.get_spread());
    book.submit({40, lob::Side::Buy, lob::OrderType::Limit, 99.0, 1});
    book.submit({41, lob::Side::Sell, lob::OrderType::Limit, 102.0, 1});
    assert(book.get_spread() == 3.0);

    book.submit({42, lob::Side::Buy, lob::OrderType::Limit, 100.0, 1});
    assert(book.get_spread() == 2.0);
    assert(book.cancel(42));
    assert(book.get_spread() == 3.0);
}

void test_cancelled_front_is_skipped() {
    lob::OrderBook book;
    book.submit({50, lob::Side::Sell, lob::OrderType::Limit, 100.0, 2});
    book.submit({51, lob::Side::Sell, lob::OrderType::Limit, 100.0, 3});
    assert(book.cancel(50));

    const auto trades = book.submit({52, lob::Side::Buy, lob::OrderType::Market, 0.0, 3});
    assert(trades.size() == 1);
    assert(trades[0].sell_order_id == 51 && trades[0].quantity == 3);
    assert(!book.get_best_ask());
}

} // namespace

int main() {
    test_fifo_priority();
    test_partial_fill_and_resting_remainder();
    test_level_exhaustion_after_cancellations();
    test_market_sweep();
    test_spread_updates();
    test_cancelled_front_is_skipped();
    std::cout << "All order-book tests passed\n";
}
