#include <AAD.hpp>
#include <HestonAADGreeks.hpp>

#include <cmath>
#include <random>
#include <stdexcept>

namespace {
constexpr unsigned int seed = 12345;

void validate_inputs(const Option& option, const HestonParams& params) {
    if (!std::isfinite(option.spot) || option.spot <= 0.0 || !std::isfinite(option.strike) ||
        option.strike <= 0.0 || !std::isfinite(option.maturity) || option.maturity <= 0.0 ||
        !std::isfinite(option.free_risk_rate) || !std::isfinite(option.dividend)) {
        throw std::invalid_argument("Heston AAD requires finite market inputs, positive "
                                    "spot/strike, and positive maturity");
    }

    switch (option.type) {
    case OptionType::Call:
    case OptionType::Put:
        break;
    default:
        throw std::invalid_argument("Heston AAD received an unknown option type");
    }

    if (!params.is_valid() || !std::isfinite(params.kappa) || !std::isfinite(params.theta) ||
        !std::isfinite(params.vol_vol) || !std::isfinite(params.rho) || !std::isfinite(params.v0)) {
        throw std::invalid_argument("Heston AAD received invalid model parameters");
    }
}
} // namespace

HestonAADGreeks::HestonAADGreeks(const Heston& pricer, std::size_t num_paths,
                                 std::size_t num_steps) :
    option_(pricer.get_option()), params_(pricer.get_params()), num_paths_(num_paths),
    num_steps_(num_steps) {
    validate_inputs(option_, params_);
    if (num_paths_ == 0 || num_steps_ == 0)
        throw std::invalid_argument("Heston AAD requires positive path and step counts");
}

HestonAADGreeksResult HestonAADGreeks::calculate() const {
    Tape tape;

    Node* spot = tape.create_node(option_.spot);
    Node* strike = tape.create_node(option_.strike);
    Node* maturity = tape.create_node(option_.maturity);
    Node* rate = tape.create_node(option_.free_risk_rate);
    Node* v0 = tape.create_node(params_.v0);
    Node* kappa = tape.create_node(params_.kappa);
    Node* long_run_variance = tape.create_node(params_.theta);
    Node* vol_of_variance = tape.create_node(params_.vol_vol);
    Node* correlation = tape.create_node(params_.rho);
    Node* dividend = tape.create_node(option_.dividend);
    Node* zero = tape.create_node(0.0);
    Node* half = tape.create_node(0.5);

    Node* dt = tape.multi_mc(maturity, 1.0 / static_cast<double>(num_steps_));
    Node* sqrt_dt = tape.sqrt(dt);
    Node* rho_perp = tape.sqrt(tape.sub(tape.create_node(1.0), tape.square(correlation)));
    Node* coef_perp = tape.mul(rho_perp, sqrt_dt);
    Node* rate_minus_dividend = tape.sub(rate, dividend);
    const std::size_t mark = tape.mark();

    std::mt19937 gen(seed);
    std::normal_distribution<double> dist(0.0, 1.0);

    for (std::size_t i = 0; i < num_paths_; ++i) {
        Node* stock = spot;
        Node* variance = v0;

        for (std::size_t j = 0; j < num_steps_; ++j) {
            const double z1 = dist(gen);
            const double z2 = dist(gen);
            Node* dW1 = tape.multi_mc(sqrt_dt, z1);
            Node* dW2 = tape.add(tape.mul(correlation, dW1), tape.multi_mc(coef_perp, z2));

            Node* variance_positive = tape.max(variance, zero);
            Node* sqrt_variance = tape.sqrt(variance_positive);
            Node* drift_variance = tape.mul(tape.sub(long_run_variance, variance_positive), kappa);
            Node* diffusion_variance = tape.mul(vol_of_variance, sqrt_variance);
            Node* d_variance =
                tape.add(tape.mul(drift_variance, dt), tape.mul(diffusion_variance, dW2));

            Node* drift_stock =
                tape.mul(tape.sub(rate_minus_dividend, tape.mul(half, variance_positive)), dt);
            Node* diffusion_stock = tape.mul(sqrt_variance, dW1);
            stock = tape.mul(stock, tape.exp(tape.add(drift_stock, diffusion_stock)));
            variance = tape.add(variance, d_variance);
        }

        Node* payoff = option_.type == OptionType::Put ? tape.max(tape.sub(strike, stock), zero)
                                                       : tape.max(tape.sub(stock, strike), zero);
        Node* discount = tape.exp(tape.multi_mc(rate, -option_.maturity));
        Node* discounted_payoff = tape.mul(payoff, discount);

        tape.backward_from(discounted_payoff, mark);
        tape.rewind(mark);
    }

    tape.backward_prefix(mark);

    HestonAADGreeksResult result{
        spot->adjoint / static_cast<double>(num_paths_),
        v0->adjoint * 2.0 * std::sqrt(params_.v0) / static_cast<double>(num_paths_),
        -maturity->adjoint / static_cast<double>(num_paths_),
        rate->adjoint / static_cast<double>(num_paths_),
    };
    if (!std::isfinite(result.delta) || !std::isfinite(result.vega) ||
        !std::isfinite(result.theta) || !std::isfinite(result.rho)) {
        throw std::runtime_error("Heston AAD produced a non-finite Greek");
    }
    return result;
}
