#pragma once

class DataStore;

/// Built-in sample data so the UI can be shown without a broker
/// (KIOSK_DEMO=1, --demo, snapshots and benchmarks).
namespace demo {

/// Fill the store with plausible values for time `t` (seconds since start).
void fill(DataStore& store, double t);

/// Synthetic history for the chart: watts, `minutes_ago` back from now.
double pv_history(double minutes_ago);
double house_history(double minutes_ago);

}  // namespace demo
