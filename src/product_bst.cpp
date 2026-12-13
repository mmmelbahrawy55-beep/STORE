#include "product_bst.h"
#include <stdexcept>

namespace stockflow {

void ProductIndex::clear(Node* node) {
    if (!node) return;
    clear(node->left);
    clear(node->right);
    delete node;
}

ProductIndex::~ProductIndex() { clear(root_); }
Product* ProductIndex::find(int id) const {
    Node* current = root_;
    while (current) {
        if (id == current->product->id) return current->product;
        current = id < current->product->id ? current->left : current->right;
    }
    return nullptr;
}

void ProductIndex::insert(Product* product) {
    Node** link = &root_;
    while (*link) {
        if ((*link)->product->id == product->id) throw std::logic_error("duplicate index key");
        link = product->id < (*link)->product->id ? &(*link)->left : &(*link)->right;
    }
    *link = new Node{product, nullptr, nullptr};
}

ProductIndex::Node* ProductIndex::erase(Node* node, int id) {
    if (!node) return nullptr;
    if (id < node->product->id) node->left = erase(node->left, id);
    else if (id > node->product->id) node->right = erase(node->right, id);
    else if (node->left && node->right) {
        // The smallest key in the right subtree replaces a two-child node.
        Node* successor = node->right;
        while (successor->left) successor = successor->left;
        node->product = successor->product;
        node->right = erase(node->right, successor->product->id);
    } else {
        Node* child = node->left ? node->left : node->right;
        delete node;
        return child;
    }
    return node;
}

void ProductIndex::inorder(const Node* node, std::vector<const Product*>& out) {
    if (!node) return;
    inorder(node->left, out);
    out.push_back(node->product);
    inorder(node->right, out);
}

std::vector<const Product*> ProductIndex::sorted() const {
    std::vector<const Product*> out;
    inorder(root_, out);
    return out;
}

void ProductIndex::describe(const Node* node, std::vector<TreeEntry>& out) {
    if (!node) return;
    out.push_back({node->product->id, node->left ? node->left->product->id : 0,
                   node->right ? node->right->product->id : 0});
    describe(node->left, out);
    describe(node->right, out);
}

std::vector<TreeEntry> ProductIndex::structure() const {
    std::vector<TreeEntry> out;
    describe(root_, out);
    return out;
}

} // namespace stockflow
