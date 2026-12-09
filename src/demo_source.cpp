#include "demo_source.h"

#include <algorithm>
#include <cmath>

#include "data_store.h"

namespace demo {

namespace {

// Smooth pseudo-noise built from a few sines; deterministic, no RNG needed.
double wobble(double t, double seed) {
    return 0.5 * std::sin(t * 0.37 + seed) + 0.3 * std::sin(t * 0.11 + seed * 2.3) +
           0.2 * std::sin(t * 0.83 + seed * 5.1);
}

}  // namespace

double pv_history(double minutes_ago) {
    // A sunny hour with a passing cloud about 35 minutes ago.
    double base = 4300 - minutes_ago * 9;
    double cloud = 1700 * std::exp(-std::pow((minutes_ago - 35) / 6.0, 2));
    return std::max(0.0, base - cloud + 180 * wobble(minutes_ago * 1.7, 1.0));
}

double house_history(double minutes_ago) {
    // Base load plus a cooking spike about 20 minutes ago.
    double spike = 2100 * std::exp(-std::pow((minutes_ago - 20) / 4.0, 2));
    return 1500 + spike + 260 * wobble(minutes_ago * 2.3, 4.0);
}

void fill(DataStore& store, double t) {
    double pv = 4250 + 220 * wobble(t, 1.0);
    double hp_in = 1350 + 40 * wobble(t, 2.0);
    double cop = 4.2 + 0.15 * wobble(t * 0.5, 3.0);
    double house = 1890 + 120 * wobble(t, 4.0);
    double battery = 1180 + 150 * wobble(t, 5.0);  // positive = charging
    double grid = house + battery - pv;            // positive = import
    double soc = std::min(100.0, 78.0 + t / 120.0);

    store.set_number("pv_power", std::round(pv));
    store.set_number("pv_energy_today", 23.4 + t / 3600.0 * pv / 1000.0);
    store.set_number("battery_soc", std::round(soc * 10) / 10);
    store.set_number("battery_power", std::round(battery));
    store.set_number("grid_power", std::round(grid));
    store.set_number("grid_import_today", 1.2);
    store.set_number("grid_export_today", 8.7);
    store.set_number("house_power", std::round(house));
    store.set_number("house_energy_today", 14.8 + t / 3600.0 * house / 1000.0);
    store.set_number("hp_power_in", std::round(hp_in));
    store.set_number("hp_power_out", std::round(hp_in * cop));
    store.set_number("hp_cop", std::round(cop * 100) / 100);
    store.set_number("hp_energy_in_today", 9.6 + t / 3600.0 * hp_in / 1000.0);
    store.set_number("hp_energy_out_today", 39.4 + t / 3600.0 * hp_in * cop / 1000.0);
    store.set_number("hp_flow_temp", 35.2 + 0.3 * wobble(t * 0.3, 6.0));
    store.set_number("hp_return_temp", 30.1 + 0.3 * wobble(t * 0.3, 7.0));
    store.set_number("dhw_temp", 48.5);
    store.set_number("outdoor_temp", 3.5);
    store.set_link(LinkState::Demo);
}

}  // namespace demo
