#include <iostream>
#include <AAD.hpp>

int main() {
    Tape tape;
    Node* x = tape.create_node(3.0);
    Node* y = tape.square(x);

    tape.backward(y);

    std::cout << "x^2 = " << y->val << '\n';
    std::cout << "d(x^2)/dx = " << x->adjoint << '\n';
}
