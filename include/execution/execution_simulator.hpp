#ifndef EXECUTION_SIMULATOR_HPP
#define EXECUTION_SIMULATOR_HPP

#include "core/clock.hpp"
#include "execution/execution_report.hpp"
#include "strategy/trade_signal.hpp"

class ExecutionSimulator
{
public:
    explicit ExecutionSimulator(int fill_qty)
        : fill_qty_(fill_qty),
          position_(0),
          avg_entry_price_(0.0),
          realized_pnl_(0.0),
          last_mark_price_(0.0)
    {
    }

    ExecutionReport on_signal(const TradeSignal &signal)
    {
        ExecutionReport report{};
        report.source_seq = signal.source_seq;
        report.execution_ts_ns = now_ns();
        report.symbol = signal.symbol;
        report.signal_type = signal.type;
        report.fill_price = signal.reference_price;
        report.fill_qty = 0;
        report.position_after_fill = position_;
        report.realized_pnl = realized_pnl_;

        last_mark_price_ = signal.reference_price;

        if (signal.type == SignalType::Buy)
        {
            execute_buy(signal.reference_price);
            report.fill_qty = fill_qty_;
        }
        else if (signal.type == SignalType::Sell)
        {
            // Long-only: a sell can only close what is held, so report the
            // quantity actually filled (0 when flat).
            report.fill_qty = execute_sell(signal.reference_price);
        }

        report.position_after_fill = position_;
        report.realized_pnl = realized_pnl_;

        return report;
    }

    int position() const
    {
        return position_;
    }

    double realized_pnl() const
    {
        return realized_pnl_;
    }

    double unrealized_pnl() const
    {
        if (position_ == 0)
        {
            return 0.0;
        }

        return (last_mark_price_ - avg_entry_price_) * static_cast<double>(position_);
    }

    double total_pnl() const
    {
        return realized_pnl_ + unrealized_pnl();
    }

    double last_mark_price() const
    {
        return last_mark_price_;
    }

private:
    void execute_buy(double price)
    {
        double total_cost =
            (avg_entry_price_ * static_cast<double>(position_)) +
            (price * static_cast<double>(fill_qty_));

        position_ += fill_qty_;

        if (position_ > 0)
        {
            avg_entry_price_ = total_cost / static_cast<double>(position_);
        }
    }

    // Returns the quantity actually sold.
    int execute_sell(double price)
    {
        if (position_ <= 0)
        {
            return 0;
        }

        int qty_to_sell = fill_qty_;
        if (qty_to_sell > position_)
        {
            qty_to_sell = position_;
        }

        double pnl_per_unit = price - avg_entry_price_;
        realized_pnl_ += pnl_per_unit * static_cast<double>(qty_to_sell);

        position_ -= qty_to_sell;

        if (position_ == 0)
        {
            avg_entry_price_ = 0.0;
        }

        return qty_to_sell;
    }

    int fill_qty_;
    int position_;
    double avg_entry_price_;
    double realized_pnl_;
    double last_mark_price_;
};

#endif