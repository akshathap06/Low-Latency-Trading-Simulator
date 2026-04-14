#include <cstdlib>
#include <iostream>
#include <thread>

#include "core/spsc_ring.hpp"
#include "market/feed_generator.hpp"
#include "market/market_event.hpp"
#include "strategy/momentum_strategy.hpp"
#include "strategy/trade_signal.hpp"

namespace
{
    const char *signal_to_string(SignalType type)
    {
        switch (type)
        {
        case SignalType::Buy:
            return "BUY";
        case SignalType::Sell:
            return "SELL";
        case SignalType::Hold:
            return "HOLD";
        default:
            return "UNKNOWN";
        }
    }
}

int main(int argc, char *argv[])
{
    int num_events = 50000;
    std::size_t market_queue_capacity = 1024;
    std::size_t signal_queue_capacity = 1024;
    std::size_t short_window = 5;
    std::size_t long_window = 20;
    double threshold = 0.02;

    if (argc >= 2)
    {
        num_events = std::atoi(argv[1]);
    }

    if (argc >= 3)
    {
        short_window = static_cast<std::size_t>(std::strtoull(argv[2], nullptr, 10));
    }

    if (argc >= 4)
    {
        long_window = static_cast<std::size_t>(std::strtoull(argv[3], nullptr, 10));
    }

    if (argc >= 5)
    {
        threshold = std::atof(argv[4]);
    }

    SPSCRing<MarketEvent> market_ring(market_queue_capacity);
    SPSCRing<TradeSignal> signal_ring(signal_queue_capacity);

    std::thread producer([&market_ring, num_events]()
                         {
        double price = 100.0;

        for (SequenceId seq = 1; seq <= static_cast<SequenceId>(num_events); ++seq)
        {
            MarketEvent event{};
            event.seq = seq;
            event.exchange_ts_ns = now_ns();
            event.receive_ts_ns = now_ns();
            event.processed_ts_ns = 0;
            event.type = EventType::Quote;
            event.symbol = make_symbol("AAPL");

            event.bid_price = price;
            event.ask_price = price + 0.02;
            event.last_price = price + 0.01;

            event.bid_size = 100;
            event.ask_size = 120;
            event.last_size = 50;

            while (!market_ring.push(event))
            {
            }

            if (seq % 2 == 0)
            {
                price += 0.03;
            }
            else
            {
                price -= 0.01;
            }
        } });

    std::thread strategy_thread([&market_ring, &signal_ring, num_events, short_window, long_window, threshold]()
                                {
        MomentumStrategy strategy(short_window, long_window, threshold);

        SequenceId processed = 0;
        MarketEvent event{};

        while (processed < static_cast<SequenceId>(num_events))
        {
            if (market_ring.pop(event))
            {
                TradeSignal signal = strategy.on_event(event);

                while (!signal_ring.push(signal))
                {
                }

                ++processed;
            }
        } });

    std::thread signal_consumer([&signal_ring, num_events]()
                                {
        SequenceId processed = 0;
        int buy_count = 0;
        int sell_count = 0;
        int hold_count = 0;

        TradeSignal signal{};

        while (processed < static_cast<SequenceId>(num_events))
        {
            if (signal_ring.pop(signal))
            {
                if (processed < 10)
                {
                    std::cout << "Signal seq=" << signal.source_seq
                              << " type=" << signal_to_string(signal.type)
                              << " price=" << signal.reference_price
                              << " short_ma=" << signal.short_moving_avg
                              << " long_ma=" << signal.long_moving_avg
                              << '\n';
                }

                if (signal.type == SignalType::Buy)
                {
                    ++buy_count;
                }
                else if (signal.type == SignalType::Sell)
                {
                    ++sell_count;
                }
                else
                {
                    ++hold_count;
                }

                ++processed;
            }
        }

        std::cout << "Processed signals: " << processed << '\n';
        std::cout << "BUY signals: " << buy_count << '\n';
        std::cout << "SELL signals: " << sell_count << '\n';
        std::cout << "HOLD signals: " << hold_count << '\n'; });

    producer.join();
    strategy_thread.join();
    signal_consumer.join();

    return 0;
}