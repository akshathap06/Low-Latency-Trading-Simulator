#ifndef MOMENTUM_STRATEGY_HPP
#define MOMENTUM_STRATEGY_HPP

#include <cstddef>
#include <deque>

#include "core/clock.hpp"
#include "market/market_event.hpp"
#include "strategy/trade_signal.hpp"

class MomentumStrategy
{
public:
    MomentumStrategy(std::size_t short_window, std::size_t long_window, double threshold)
        : short_window_(short_window),
          long_window_(long_window),
          threshold_(threshold),
          short_sum_(0.0),
          long_sum_(0.0)
    {
    }

    TradeSignal on_event(const MarketEvent &event)
    {
        update_windows(event.last_price);

        TradeSignal signal{};
        signal.source_seq = event.seq;
        signal.signal_ts_ns = now_ns();
        signal.symbol = event.symbol;
        signal.reference_price = event.last_price;
        signal.short_moving_avg = short_average();
        signal.long_moving_avg = long_average();
        signal.type = decide_signal();

        return signal;
    }

private:
    void update_windows(double price)
    {
        short_prices_.push_back(price);
        short_sum_ += price;

        if (short_prices_.size() > short_window_)
        {
            short_sum_ -= short_prices_.front();
            short_prices_.pop_front();
        }

        long_prices_.push_back(price);
        long_sum_ += price;

        if (long_prices_.size() > long_window_)
        {
            long_sum_ -= long_prices_.front();
            long_prices_.pop_front();
        }
    }

    double short_average() const
    {
        if (short_prices_.empty())
        {
            return 0.0;
        }

        return short_sum_ / static_cast<double>(short_prices_.size());
    }

    double long_average() const
    {
        if (long_prices_.empty())
        {
            return 0.0;
        }

        return long_sum_ / static_cast<double>(long_prices_.size());
    }

    SignalType decide_signal() const
    {
        if (short_prices_.size() < short_window_ || long_prices_.size() < long_window_)
        {
            return SignalType::Hold;
        }

        double short_avg = short_average();
        double long_avg = long_average();

        if (short_avg > long_avg + threshold_)
        {
            return SignalType::Buy;
        }

        if (short_avg < long_avg - threshold_)
        {
            return SignalType::Sell;
        }

        return SignalType::Hold;
    }

    std::size_t short_window_;
    std::size_t long_window_;
    double threshold_;

    std::deque<double> short_prices_;
    std::deque<double> long_prices_;

    double short_sum_;
    double long_sum_;
};

#endif