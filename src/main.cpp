#include "order_book.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

std::vector<std::string> split_csv_line(const std::string& line) {
    std::vector<std::string> fields;
    std::stringstream stream(line);
    std::string field;
    while (std::getline(stream, field, ',')) {
        fields.push_back(field);
    }
    if (!line.empty() && line.back() == ',') {
        fields.emplace_back();
    }
    return fields;
}

double parse_price(const std::string& value) {
    std::size_t consumed = 0;
    const double price = std::stod(value, &consumed);
    if (consumed != value.size()) {
        throw std::invalid_argument("invalid price: " + value);
    }
    return price;
}

std::uint64_t parse_quantity(const std::string& value) {
    if (value.empty() || value.front() == '-' ||
        !std::all_of(value.begin(), value.end(), [](unsigned char ch) {
            return std::isdigit(ch) != 0;
        })) {
        throw std::invalid_argument("invalid quantity: " + value);
    }
    std::size_t consumed = 0;
    const unsigned long long quantity = std::stoull(value, &consumed);
    if (consumed != value.size()) {
        throw std::invalid_argument("invalid quantity: " + value);
    }
    return static_cast<std::uint64_t>(quantity);
}

lob::Side parse_side(const std::string& value) {
    if (value == "BUY") {
        return lob::Side::Buy;
    }
    if (value == "SELL") {
        return lob::Side::Sell;
    }
    throw std::invalid_argument("side must be BUY or SELL: " + value);
}

std::size_t replay_csv(const std::string& filename) {
    std::ifstream input(filename);
    if (!input) {
        throw std::runtime_error("cannot open CSV file: " + filename);
    }

    lob::OrderBook book;
    std::string line;
    std::size_t line_number = 0;
    std::size_t events = 0;
    while (std::getline(input, line)) {
        ++line_number;
        if (line.empty()) {
            continue;
        }
        const auto fields = split_csv_line(line);
        if (line_number == 1 && fields.size() > 0 && fields[0] == "timestamp") {
            continue;
        }
        try {
            if (fields.size() != 7) {
                throw std::invalid_argument("expected 7 CSV columns");
            }
            const std::uint64_t order_id = parse_quantity(fields[2]);
            if (fields[1] == "CANCEL") {
                book.cancel(order_id);
            } else if (fields[1] == "NEW") {
                const lob::Side side = parse_side(fields[3]);
                const lob::OrderType type = fields[4] == "LIMIT"
                                                ? lob::OrderType::Limit
                                                : fields[4] == "MARKET"
                                                      ? lob::OrderType::Market
                                                      : throw std::invalid_argument(
                                                            "type must be LIMIT or MARKET");
                const double price = fields[5].empty() ? 0.0 : parse_price(fields[5]);
                const std::uint64_t quantity = parse_quantity(fields[6]);
                book.submit({order_id, side, type, price, quantity});
            } else {
                throw std::invalid_argument("action must be NEW or CANCEL");
            }
            ++events;
        } catch (const std::exception& error) {
            throw std::runtime_error("CSV line " + std::to_string(line_number) + ": " +
                                     error.what());
        }
    }

    std::cout << "Replayed " << events << " events\n";
    const auto bid = book.get_best_bid();
    if (bid) {
        std::cout << "Best bid: " << std::fixed << std::setprecision(2) << *bid << '\n';
    } else {
        std::cout << "Best bid: none\n";
    }
    const auto ask = book.get_best_ask();
    if (ask) {
        std::cout << "Best ask: " << std::fixed << std::setprecision(2) << *ask << '\n';
    } else {
        std::cout << "Best ask: none\n";
    }
    const auto spread = book.get_spread();
    if (spread) {
        std::cout << "Spread: " << std::fixed << std::setprecision(2) << *spread << '\n';
    } else {
        std::cout << "Spread: unavailable\n";
    }
    return events;
}

void run_benchmark(std::size_t event_count) {
    lob::OrderBook book;
    std::mt19937_64 random(0x5EED);
    std::uniform_int_distribution<int> kind(0, 99);
    std::uniform_int_distribution<int> price_tick(9500, 10500);
    std::uniform_int_distribution<std::uint64_t> quantity(1, 25);
    std::uniform_int_distribution<std::uint64_t> cancel_id(1, event_count);

    const auto start = std::chrono::steady_clock::now();
    for (std::size_t i = 1; i <= event_count; ++i) {
        const int event_kind = kind(random);
        const std::uint64_t id = static_cast<std::uint64_t>(i);
        if (event_kind < 60) {
            const lob::Side side = (random() & 1U) == 0 ? lob::Side::Buy : lob::Side::Sell;
            const double price = static_cast<double>(price_tick(random)) / 100.0;
            book.submit({id, side, lob::OrderType::Limit, price, quantity(random)});
        } else if (event_kind < 85) {
            const lob::Side side = (random() & 1U) == 0 ? lob::Side::Buy : lob::Side::Sell;
            book.submit({id, side, lob::OrderType::Market, 0.0, quantity(random)});
        } else {
            book.cancel(cancel_id(random));
        }
    }
    const auto elapsed = std::chrono::duration<double>(
        std::chrono::steady_clock::now() - start).count();
    const double throughput = elapsed > 0.0 ? static_cast<double>(event_count) / elapsed : 0.0;
    std::cout << "Processed " << event_count << " events in " << std::fixed
              << std::setprecision(3) << elapsed << " s (" << std::setprecision(0)
              << throughput << " orders/sec)\n";
}

void print_usage(const char* executable) {
    std::cerr << "Usage:\n  " << executable << " --replay <orders.csv>\n  "
              << executable << " --benchmark [event-count]\n";
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc >= 3 && std::string(argv[1]) == "--replay") {
            replay_csv(argv[2]);
            return 0;
        }
        if (argc >= 2 && std::string(argv[1]) == "--benchmark") {
            const std::size_t events = argc >= 3
                                           ? static_cast<std::size_t>(parse_quantity(argv[2]))
                                           : 100000;
            if (events == 0) {
                throw std::invalid_argument("benchmark event-count must be greater than zero");
            }
            run_benchmark(events);
            return 0;
        }
        print_usage(argv[0]);
        return 2;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
