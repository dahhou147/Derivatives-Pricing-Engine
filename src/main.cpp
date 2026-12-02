#include <iostream>
#include <HestonAADGreeks.hpp>

int main() {
    Option option{100.0, 100.0, 1.0, 0.05, 0.02, OptionType::Call};
    HestonParams params{2.0, 0.04, 0.5, -0.7, 0.04};
    Heston heston_pricer(option, params);

    HestonAADGreeks greeks_calculator(heston_pricer);
    HestonAADGreeksResult result = greeks_calculator.calculate();

    std::cout << "Delta: " << result.delta << std::endl;
    std::cout << "Vega: " << result.vega << std::endl;
    std::cout << "Theta: " << result.theta << std::endl;
    std::cout << "Rho: " << result.rho << std::endl;

    return 0;
}