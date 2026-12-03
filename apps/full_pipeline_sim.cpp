#include <cstdlib>
#include <iostream>
#include <thread>

#include "core/clock.hpp"
#include "core/spsc_ring.hpp"
#include "execution/execution_report.hpp"
#include "execution/execution_simulator.hpp"
#include "execution/full_pipeline_json_writer.hpp"
#include "execution/full_pipeline_result.hpp"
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
    std::size_t execution_queue_capacity = 1024;

    std::size_t short_window = 5;
    std::size_t long_window = 20;
    double threshold = 0.02;
    int fill_qty = 10;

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

    if (argc >= 6)
    {
        fill_qty = std::atoi(argv[5]);
    }

    SPSCRing<MarketEvent> market_ring(market_queue_capacity);
    SPSCRing<TradeSignal> signal_ring(signal_queue_capacity);
    SPSCRing<ExecutionReport> execution_ring(execution_queue_capacity);

    FullPipelineResult result{};
    result.input_num_events = num_events;
    result.input_short_window = short_window;
    result.input_long_window = long_window;
    result.input_threshold = threshold;
    result.input_fill_qty = fill_qty;

    TimestampNs sim_start_ns = now_ns();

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

            // Four 10-tick phases (rally, pullback, grind up, sell-off) whose
            // moves sum to zero over each 40-tick cycle, so the synthetic price
            // oscillates around its start instead of drifting below zero.
            int phase = static_cast<int>(seq % 40);

            if (phase < 10)
            {
                price += 0.08;
            }
            else if (phase < 20)
            {
                price -= 0.06;
            }
            else if (phase < 30)
            {
                price += 0.03;
            }
            else
            {
                price -= 0.05;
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

    std::thread execution_thread([&signal_ring, &execution_ring, &result, num_events, fill_qty]()
                                 {
        ExecutionSimulator executor(fill_qty);

        SequenceId processed = 0;
        TradeSignal signal{};

        while (processed < static_cast<SequenceId>(num_events))
        {
            if (signal_ring.pop(signal))
            {
                ExecutionReport report = executor.on_signal(signal);

                while (!execution_ring.push(report))
                {
                }

                ++processed;
            }
        }

        result.final_position = executor.position();
        result.final_realized_pnl = executor.realized_pnl();
        result.final_unrealized_pnl = executor.unrealized_pnl();
        result.final_total_pnl = executor.total_pnl();
        result.final_mark_price = executor.last_mark_price(); });

    std::thread report_consumer([&execution_ring, &result, num_events]()
                                {
        SequenceId processed = 0;

        ExecutionReport report{};

        while (processed < static_cast<SequenceId>(num_events))
        {
            if (execution_ring.pop(report))
            {
                if (processed < 10)
                {
                    std::cout << "Execution seq=" << report.source_seq
                              << " signal=" << signal_to_string(report.signal_type)
                              << " fill_price=" << report.fill_price
                              << " fill_qty=" << report.fill_qty
                              << " position=" << report.position_after_fill
                              << " realized_pnl=" << report.realized_pnl
                              << '\n';
                }

                if (report.signal_type == SignalType::Buy)
                {
                    ++result.buy_signals;
                }
                else if (report.signal_type == SignalType::Sell)
                {
                    ++result.sell_signals;
                }
                else
                {
                    ++result.hold_signals;
                }

                ++processed;
            }
        }

        result.total_events = static_cast<int>(processed); });

    producer.join();
    strategy_thread.join();
    execution_thread.join();
    report_consumer.join();

    TimestampNs sim_end_ns = now_ns();
    result.total_runtime_ns = sim_end_ns - sim_start_ns;
    result.total_runtime_s = static_cast<double>(result.total_runtime_ns) / 1'000'000'000.0;

    std::cout << "Processed execution reports: " << result.total_events << '\n';
    std::cout << "BUY signals: " << result.buy_signals << '\n';
    std::cout << "SELL signals: " << result.sell_signals << '\n';
    std::cout << "HOLD signals: " << result.hold_signals << '\n';
    std::cout << "Final position: " << result.final_position << '\n';
    std::cout << "Final realized PnL: " << result.final_realized_pnl << '\n';
    std::cout << "Final unrealized PnL: " << result.final_unrealized_pnl << '\n';
    std::cout << "Final total PnL: " << result.final_total_pnl << '\n';
    std::cout << "Final mark price: " << result.final_mark_price << '\n';
    std::cout << "Total runtime (ns): " << result.total_runtime_ns << '\n';
    std::cout << "Total runtime (s): " << result.total_runtime_s << '\n';

    write_full_pipeline_result_json(result, "full_pipeline_result.json");
    std::cout << "Wrote full_pipeline_result.json\n";

    return 0;
}