#ifndef PRICER_AAD_HPP
#define PRICER_AAD_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <vector>

struct Fwd {
    double val;
    std::vector<double> grad;
};

inline Fwd operator+(const Fwd& a, const Fwd& b) {
    Fwd r{a.val + b.val, std::vector<double>(a.grad.size())};
    for (std::size_t i = 0; i < a.grad.size(); ++i)
        r.grad[i] = a.grad[i] + b.grad[i];
    return r;
}

inline Fwd operator*(const Fwd& a, const Fwd& b) {
    Fwd r{a.val * b.val, std::vector<double>(a.grad.size())};
    for (std::size_t i = 0; i < a.grad.size(); ++i)
        r.grad[i] = b.val * a.grad[i] + a.val * b.grad[i];
    return r;
}

inline Fwd sin(const Fwd& a) {
    Fwd r{std::sin(a.val), std::vector<double>(a.grad.size())};
    for (std::size_t i = 0; i < a.grad.size(); ++i)
        r.grad[i] = std::cos(a.val) * a.grad[i];
    return r;
}

struct Node;

struct Edge {
    Node* parent;
    double derivative;
};

struct Node {
    double val = 0.0;
    double adjoint = 0.0;
    std::vector<Edge> parents;
};

struct Tape {
    std::vector<std::unique_ptr<Node>> nodes;

    Node* create_node(double val) {
        auto node = std::make_unique<Node>();
        node->val = val;
        Node* ptr = node.get();
        nodes.push_back(std::move(node));
        return ptr;
    }

    std::size_t mark() const {
        return nodes.size();
    }

    Node* add(Node* a, Node* b) {
        Node* r = create_node(a->val + b->val);
        r->parents.push_back({a, 1.0});
        r->parents.push_back({b, 1.0});
        return r;
    }

    Node* sub(Node* a, Node* b) {
        Node* r = create_node(a->val - b->val);
        r->parents.push_back({a, 1.0});
        r->parents.push_back({b, -1.0});
        return r;
    }

    Node* mul(Node* a, Node* b) {
        Node* r = create_node(a->val * b->val);
        r->parents.push_back({a, b->val});
        r->parents.push_back({b, a->val});
        return r;
    }

    Node* div(Node* a, Node* b) {
        Node* r = create_node(a->val / b->val);
        r->parents.push_back({a, 1.0 / b->val});
        r->parents.push_back({b, -a->val / (b->val * b->val)});
        return r;
    }

    Node* sin(Node* a) {
        Node* r = create_node(std::sin(a->val));
        r->parents.push_back({a, std::cos(a->val)});
        return r;
    }

    Node* cos(Node* a) {
        Node* r = create_node(std::cos(a->val));
        r->parents.push_back({a, -std::sin(a->val)});
        return r;
    }

    Node* exp(Node* a) {
        double e = std::exp(a->val);
        Node* r = create_node(e);
        r->parents.push_back({a, e});
        return r;
    }

    Node* log(Node* a) {
        Node* r = create_node(std::log(a->val));
        r->parents.push_back({a, 1.0 / a->val});
        return r;
    }

    Node* max(Node* a, Node* b) {
        Node* r = create_node(std::max(a->val, b->val));
        if (a->val > b->val) {
            r->parents.push_back({a, 1.0});
            r->parents.push_back({b, 0.0});
        } else {
            r->parents.push_back({a, 0.0});
            r->parents.push_back({b, 1.0});
        }
        return r;
    }

    void backward(Node* output) {
        output->adjoint = 1.0;
        for (auto it = nodes.rbegin(); it != nodes.rend(); ++it) {
            Node* n = it->get();
            for (auto& e : n->parents)
                e.parent->adjoint += n->adjoint * e.derivative;
        }
    }

    void backward_from(Node* output, std::size_t mark) {
        output->adjoint = 1.0;
        for (std::size_t i = nodes.size(); i-- > mark;) {
            Node* n = nodes[i].get();
            for (auto& e : n->parents)
                e.parent->adjoint += n->adjoint * e.derivative;
        }
    }

    void backward_prefix(std::size_t mark) {
        for (std::size_t i = mark; i-- > 0;) {
            Node* n = nodes[i].get();
            for (auto& e : n->parents)
                e.parent->adjoint += n->adjoint * e.derivative;
        }
    }

    void rewind(std::size_t mark) {
        nodes.erase(nodes.begin() + mark, nodes.end());
    }

    Node* multi_mc(Node* a, double b) {
        Node* r = create_node(a->val * b);
        r->parents.push_back({a, b});
        return r;
    }

    Node* square(Node* a) {
        Node* r = create_node(a->val * a->val);
        r->parents.push_back({a, 2.0 * a->val});
        return r;
    }

    Node* sqrt(Node* a) {
        if (a->val < 0.0)
            throw std::domain_error("Cannot differentiate sqrt of a negative value");
        const double value = std::sqrt(a->val);
        Node* r = create_node(value);
        r->parents.push_back({a, value > 0.0 ? 0.5 / value : 0.0});
        return r;
    }

    void reset() {
        for (auto& n : nodes)
            n->adjoint = 0.0;
    }

    void clear() {
        nodes.clear();
    }
};

#endif