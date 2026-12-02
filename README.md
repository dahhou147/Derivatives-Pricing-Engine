# Derivatives Pricing Engine

A C++20 quantitative-finance project for pricing equity options, computing Greeks, calibrating stochastic-volatility parameters, and estimating sensitivities by Adjoint Algorithmic Differentiation (AAD).

The engine currently implements two option-pricing models:

- **Black-Scholes-Merton**, for analytical European option prices and Greeks;
- **Heston**, for European options under stochastic volatility.

It also includes implied-volatility inversion, Heston parameter calibration, Monte Carlo simulation, and a reverse-mode AAD tape.

---

## Mathematical models

### Black-Scholes-Merton

For an underlying with spot price $S_0$, strike $K$, risk-free rate $r$, continuous dividend yield $q$, maturity $T$, and volatility $\sigma$, the model assumes

$$
dS_t=(r-q)S_t\,dt+\sigma S_t\,dW_t.
$$

The implementation first computes

$$
d_1=\frac{\ln(S_0/K)+(r-q+\sigma^2/2)T}{\sigma\sqrt{T}},
\qquad
d_2=d_1-\sigma\sqrt{T}.
$$

European option prices are then

$$
C=S_0e^{-qT}\Phi(d_1)-Ke^{-rT}\Phi(d_2),
$$

$$
P=Ke^{-rT}\Phi(-d_2)-S_0e^{-qT}\Phi(-d_1),
$$

where $\Phi$ is the standard normal cumulative distribution function.

### Heston stochastic-volatility model

The Heston model allows volatility to vary randomly:

$$
dS_t=(r-q)S_t\,dt+\sqrt{v_t}S_t\,dW_t^S,
$$

$$
dv_t=\kappa(\theta-v_t)\,dt+\sigma_v\sqrt{v_t}\,dW_t^v,
$$

$$
dW_t^S dW_t^v=\rho\,dt.
$$

The parameters are:

| Parameter | Meaning |
| --- | --- |
| $\kappa$ | Speed of mean reversion |
| $\theta$ | Long-run variance |
| $\sigma_v$ | Volatility of variance |
| $\rho$ | Spot/variance correlation |
| $v_0$ | Initial variance |

The engine uses the Heston characteristic function and Fourier inversion. For $j=1,2$, the affine characteristic function has the form

$$
\phi_j(u)=\exp\left(C_j(u,T)+D_j(u,T)v_0+i u\ln S_0\right),
$$

where $\phi_1$ is the characteristic function of $\ln S_T$ under the share measure (underlying as numéraire) and $\phi_2$ the one under the risk-neutral measure. The two risk-adjusted probabilities are recovered with the Gil-Pelaez inversion

$$
P_j=\frac{1}{2}+\frac{1}{\pi}\int_0^\infty
\mathbb{Re}\left[
\frac{e^{-iu\ln K}\phi_j(u)}{iu}
\right]du,
$$

and the call price is

$$
C=S_0e^{-qT}P_1-Ke^{-rT}P_2.
$$

The put price follows from put-call parity:

$$
P=C-S_0e^{-qT}+Ke^{-rT}.
$$

The Feller condition,

$$
2\kappa\theta>\sigma_v^2,
$$

guarantees that the variance process $v_t$ stays strictly positive. When it is violated, the variance can reach zero (and is reflected there).

---

## Numerical methods

### Gauss-Legendre quadrature

The Heston Fourier integrals are evaluated with 32-point Gauss-Legendre quadrature. On an interval $[a,b]$,

$$
\int_a^b f(u)\,du
\approx
\frac{b-a}{2}\sum_{i=1}^{32}w_i
f\left(\frac{a+b}{2}+\frac{b-a}{2}x_i\right).
$$

The integration range is split into short intervals near zero and larger intervals farther along the positive real axis. This reduces the impact of the highly oscillatory integrand and its behavior near $u=0$.

### Brent-Dekker root finding

Implied volatilities are obtained by solving

$$
P_{\mathrm{BS}}(\sigma)-P_{\mathrm{market}}=0.
$$

The project brackets the solution in $[10^{-6},5]$ and uses Brent-Dekker interpolation, secant steps, or bisection to improve reliability. Convergence is reported explicitly rather than returning a false root when no valid bracket exists.

### Heston calibration

Heston parameters are calibrated against a set of market observations using Ceres Solver with the Levenberg-Marquardt trust-region algorithm ([Ceres Solver documentation](https://ceres-solver.readthedocs.io/latest/nnls_solving.html)). The objective compares Heston-model implied volatility with market implied volatility:

The calibrator takes market option quotes (`MarketOptionData`) as input; it does not load a pre-built volatility surface from a file. For each quote, it first infers the market Black-Scholes implied volatility from the market price. During optimization, it prices the same quote with Heston, converts that price to a Black-Scholes implied volatility, and minimizes the difference from the market implied volatility.

$$
\min_{\kappa,\theta,\sigma_v,\rho,v_0}
\sum_i
\left[
\sigma_{\mathrm{Heston}}(S_i,K_i,T_i;r_i,q_i)
-\sigma_{\mathrm{market},i}
\right]^2.
$$

For each observation, the residual is computed by pricing the option with the Heston model, inverting the price into a Black-Scholes implied volatility, and subtracting the market implied volatility. The Jacobian is obtained numerically with central finite differences. The optimizer also adds a penalty when

$$
2\kappa\theta-\sigma_v^2<0.
$$

Parameter bounds keep the optimization within economically reasonable and numerically stable ranges.

### Monte Carlo simulation

The Monte Carlo example simulates geometric Brownian motion with the log scheme:

$$
\ln S_{t+\Delta t} =
\ln S_t+
\left(r-q-\frac12\sigma^2\right)\Delta t+
\sigma\sqrt{\Delta t}\,Z,
\qquad Z\sim N(0,1).
$$

This scheme is exact for GBM at the grid dates, so a single time step would be enough for a European payoff; the multi-step path is kept so the example extends directly to path-dependent payoffs.

For a European call, the Monte Carlo estimate is

$$
\widehat C=e^{-rT}
\frac1N\sum_{n=1}^{N}\max(S_T^{(n)}-K,0).
$$

The example uses a fixed random seed, 10,000 paths, and 1,000 time steps for reproducible Greek estimates.

---

## Reverse-mode Adjoint Algorithmic Differentiation (AAD)

AAD computes derivatives by recording elementary operations on a tape and propagating adjoints backward through the computational graph.

For each operation

$$
y=f(x_1,\ldots,x_n),
$$

the adjoint of every input is updated as

$$
\bar{x}_i =
\bar{x}_i+
\bar{y}\frac{\partial y}{\partial x_i},
\qquad
\bar{y}=\frac{\partial \mathcal{P}}{\partial y},
$$

where $\mathcal{P}$ is the terminal value, such as the discounted Monte Carlo payoff.

The `Tape` in `src/utils/AAD.hpp` supports nodes and derivatives for addition, subtraction, multiplication, division, exponential, logarithm, square, square root, sine, cosine, and the maximum payoff function.

For a Monte Carlo portfolio, reverse mode computes sensitivities such as

$$
\Delta=\frac{\partial \widehat C}{\partial S_0},
\qquad
\mathcal V=\frac{\partial \widehat C}{\partial\sigma},
\qquad
\mathrm{Rho}=\frac{\partial \widehat C}{\partial r},
\qquad
\Theta=-\frac{\partial \widehat C}{\partial T}.
$$

Here $\Theta$ is the derivative with respect to calendar time, hence the minus sign on the derivative with respect to maturity $T$.

Each simulated payoff is propagated backward using `backward_from`, the path-specific nodes are rewound, and the fixed input adjoints are accumulated. The final values are divided by the number of paths.

This reverse-mode approach avoids a separate Monte Carlo simulation for each input sensitivity.

**Limitation:** pathwise AAD works for Delta and Vega, but not for Gamma. The second derivative of the payoff $\max(S_T-K,0)$ is zero almost everywhere (a Dirac mass at $K$), so the pathwise estimator is not valid for it.

---

## Greeks

Analytical Black-Scholes Greeks are available for Delta, Gamma, Vega, Theta, and Rho.

For example,

$$
\Delta_{\text{call}}
=e^{-qT}\Phi(d_1),
\qquad
\Delta_{\text{put}}
=e^{-qT}(\Phi(d_1)-1),
$$

$$ 
\Gamma =
\frac{e^{-qT}\phi(d_1)}
{S_0\sigma\sqrt T},
\qquad
\mathcal V
=S_0e^{-qT}\phi(d_1)\sqrt T,
$$

where $\phi$ is the standard normal density.

The Heston Greeks are implemented as finite-difference sensitivity estimates around the Heston pricer.

---

## Build

Requirements:

- C++20 compiler;
- CMake 3.20 or newer;
- Boost;
- Eigen3;
- Ceres Solver;
- GoogleTest;
- optional NLopt and QuantLib support.

```bash
cmake -S . -B build
cmake --build build --parallel
```

## Run

Run the Monte Carlo plus AAD example:

```bash
./build/bin/pricer
```

Run the small AAD demonstration:

```bash
./build/bin/aad_example
```

Run the complete build script:

```bash
./run.sh
```

Run tests:

```bash
ctest --test-dir build --output-on-failure
```

---

## Project structure

```text
src/
├── models/       Black-Scholes and Heston implementation
├── greeks/       Analytical and model Greeks
├── calibration/  Implied-volatility and Heston calibration
├── utils/        Quadrature, root finding, and AAD
├── test/         GoogleTest unit tests
└── main.cpp      Monte Carlo AAD example
```

---

## References

- F. Black and M. Scholes, "The Pricing of Options and Corporate Liabilities," *Journal of Political Economy*, 1973.
- R. C. Merton, "Theory of Rational Option Pricing," *Bell Journal of Economics and Management Science*, 1973.
- S. L. Heston, "A Closed-Form Solution for Options with Stochastic Volatility and Applications to Bond and Currency Options," *Review of Financial Studies*, 1993.
- G. W. Gil-Pelaez, "Note on the Inversion Theorem," *Biometrika*, 1951.
- P. Carr and D. B. Madan, "Option Valuation Using the Fast Fourier Transform," *Journal of Computational Finance*, 1999.
- A. Griewank and A. Walther, *Evaluating Derivatives: Principles and Techniques of Algorithmic Differentiation*, SIAM, 2nd edition, 2008.
- R. P. Brent, *Algorithms for Minimization without Derivatives*, Prentice-Hall, 1973.
- Ceres Solver documentation: <https://ceres-solver.org/>
