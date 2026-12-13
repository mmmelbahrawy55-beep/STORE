#pragma once
#include "models.h"

namespace stockflow {

struct TreeEntry { int id, left, right; };

// The BST owns only index nodes; the product pointer refers into the catalog.
class ProductIndex {
    struct Node { Product* product; Node* left; Node* right; };
    Node* root_ = nullptr;
    static Node* erase(Node* node, int id);
    static void clear(Node* node);
    static void inorder(const Node* node, std::vector<const Product*>& out);
    static void describe(const Node* node, std::vector<TreeEntry>& out);
public:
    ProductIndex() = default;
    ~ProductIndex();
    ProductIndex(const ProductIndex&) = delete;
    ProductIndex& operator=(const ProductIndex&) = delete;
    Product* find(int id) const;
    void insert(Product* product);
    void remove(int id) { root_ = erase(root_, id); }
    std::vector<const Product*> sorted() const;
    std::vector<TreeEntry> structure() const;
};

} // namespace stockflow
