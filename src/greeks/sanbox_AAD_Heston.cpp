#include <HestonModel.hpp>
#include <types.hpp>
#include <AAD.hpp>
#include <random>
/*
this should be called after the calibration of the parametres of the modele;
*/
constexpr int seed = 12345;
constexpr int num_paths = 10000;
constexpr int num_steps = 1000;

struct Greeks{
    Option option;
    HestonParams params{};
    double delta = 0.0;
    double gamma = 0.0;
    double vega = 0.0;
    double theta = 0.0;
    double rho = 0.0;
};

class HestonGreeks{
    private : 
    Heston pricer ;
    HestonParams params;
    Option option;
    std::vector<Greeks> greeks;
    public : 
    HestonGreeks(Heston pricer_): pricer(pricer_){
        params = pricer.get_params();
        option= pricer.get_option();
    }
    Tape tape;
    Node * spot = tape.create_node(option.spot);
    Node * strike = tape.create_node(option.strike);
    Node * maturity = tape.create_node(option.maturity);
    Node * free_risk_rate = tape.create_node(option.free_risk_rate);
    Node * dividend = tape.create_node(option.dividend);
    Node * kappa = tape.create_node(params.kappa);
    Node * theta = tape.create_node(params.theta);
    Node * vol_vol = tape.create_node(params.vol_vol);
    Node * rho = tape.create_node(params.rho);
    Node * v0 = tape.create_node(params.v0);

    int mark = tape.mark();
    std::mt19937 gen{seed};
    std::normal_distribution<double> dist{0.0, 1.0};

    void GetGreeks(){

        

    }


};

/*
* le modele doit etre calibré avant d'utiliser cette classe 
* apres une position de l'option, on veut calculer les greeks de l'option par la methode AAD
* on va utiliser la classe HestonGreeks pour calculer les greeks de l'option
*/