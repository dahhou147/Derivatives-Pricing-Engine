#ifndef HESTON_AAD_GREEKS_HPP
#define HESTON_AAD_GREEKS_HPP

#include <HestonModel.hpp>

#include <cstddef>

struct HestonAADGreeksResult {
    double delta = 0.0;
    double vega = 0.0;
    double theta = 0.0;
    double rho = 0.0;
};

class HestonAADGreeks {
private:
    Option option_;
    HestonParams params_;
    std::size_t num_paths_;
    std::size_t num_steps_;

public:
    explicit HestonAADGreeks(const Heston& pricer, std::size_t num_paths = 10000,
                             std::size_t num_steps = 1000);
    HestonAADGreeksResult calculate() const;
};

#endif
