#pragma once
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <stdexcept>

using Key_t = int;
using Value_t = std::string;

struct Node
{
    bool isLeaf;
    std::vector<Key_t> m_keys;
    std::vector<Value_t> m_values;     // leaves only
    std::vector<Node *> m_children;    // internal nodes only
    Node *next = nullptr;              // leaves only

    explicit Node(bool L) : isLeaf(L) {}

    static Node *makeLeaf(const Key_t &K, const Value_t &V)
    {
        Node *n = new Node(true);
        n->m_keys.push_back(K);
        n->m_values.push_back(V);
        return n;
    }
    static Node *makeInternal(const Key_t &sep, Node *left, Node *right)
    {
        Node *n = new Node(false);
        n->m_keys.push_back(sep);
        n->m_children = {left, right};
        return n;
    }
};

struct SplitResult
{
    Key_t m_key;
    Node *m_right = nullptr; // nullptr means no split
    bool m_inserted = true;  // false if we replaced an existing value
};

class BPlusTree
{
private:
    int m_order;
    Node *m_root = nullptr;
    size_t m_size = 0;

    void destroy(Node *n)
    {
        if (!n)
            return;
        for (Node *c : n->m_children) // empty for leaves
            destroy(c);
        delete n;
    }

    bool overfull(const Node *n) const { return (int)n->m_keys.size() >= m_order; }

    // leaf: right half moves to a new leaf, its first key is COPIED up
    SplitResult splitLeaf(Node *n)
    {
        size_t mid = n->m_keys.size() / 2;
        Node *right = new Node(true);
        right->m_keys.assign(n->m_keys.begin() + mid, n->m_keys.end());
        right->m_values.assign(n->m_values.begin() + mid, n->m_values.end());
        n->m_keys.resize(mid);
        n->m_values.resize(mid);

        right->next = n->next; // keep the leaf chain in order
        n->next = right;
        return {right->m_keys.front(), right};
    }

    // internal: middle key is PUSHED up (removed from both halves)
    SplitResult splitInternal(Node *n)
    {
        size_t mid = n->m_keys.size() / 2;
        Key_t promoted = n->m_keys[mid];

        Node *right = new Node(false);
        right->m_keys.assign(n->m_keys.begin() + mid + 1, n->m_keys.end());
        right->m_children.assign(n->m_children.begin() + mid + 1, n->m_children.end());
        n->m_keys.resize(mid);
        n->m_children.resize(mid + 1);
        return {promoted, right};
    }

    SplitResult insertRec(Node *n, const Key_t &k, const Value_t &v)
    {
        if (n->isLeaf)
        {
            size_t pos = std::lower_bound(n->m_keys.begin(), n->m_keys.end(), k) - n->m_keys.begin();

            if (pos < n->m_keys.size() && n->m_keys[pos] == k) // already there: update
            {
                n->m_values[pos] = v;
                SplitResult r;
                r.m_inserted = false;
                return r;
            }

            n->m_keys.insert(n->m_keys.begin() + pos, k);
            n->m_values.insert(n->m_values.begin() + pos, v);
            return overfull(n) ? splitLeaf(n) : SplitResult{};
        }

        size_t idx = std::upper_bound(n->m_keys.begin(), n->m_keys.end(), k) - n->m_keys.begin();
        SplitResult s = insertRec(n->m_children[idx], k, v);
        if (!s.m_right)
            return s; // child didn't split

        n->m_keys.insert(n->m_keys.begin() + idx, s.m_key); // adopt the new sibling
        n->m_children.insert(n->m_children.begin() + idx + 1, s.m_right);
        return overfull(n) ? splitInternal(n) : SplitResult{};
    }

    // descend to the leaf where k belongs (nullptr if the tree is empty)
    Node *findLeaf(const Key_t &k) const
    {
        Node *n = m_root;
        while (n && !n->isLeaf)
        {
            size_t idx = std::upper_bound(n->m_keys.begin(), n->m_keys.end(), k) - n->m_keys.begin();
            n = n->m_children[idx];
        }
        return n;
    }

public:
    explicit BPlusTree(int order) : m_order(order)
    {
        if (order < 3)
            throw std::invalid_argument("order must be >= 3");
    }
    ~BPlusTree() { destroy(m_root); }
    BPlusTree(const BPlusTree &) = delete;
    BPlusTree &operator=(const BPlusTree &) = delete;

    size_t size() const { return m_size; }

    bool insert(const Key_t &k, const Value_t &v);
    bool erase(const Key_t &k); // lazy delete for now

    // pointer to the value, or nullptr if the key is missing
    Value_t *find(const Key_t &k) const
    {
        Node *leaf = findLeaf(k);
        if (!leaf)
            return nullptr;
        auto it = std::lower_bound(leaf->m_keys.begin(), leaf->m_keys.end(), k);
        if (it == leaf->m_keys.end() || *it != k)
            return nullptr;
        return &leaf->m_values[it - leaf->m_keys.begin()];
    }

    bool contains(const Key_t &k) const { return find(k) != nullptr; }

    // like std::map: inserts an empty value if the key is missing
    Value_t &operator[](const Key_t &k)
    {
        if (Value_t *v = find(k))
            return *v;
        insert(k, Value_t{});
        return *find(k);
    }

    // call visit(key, value) for every entry, in sorted order
    template <class F>
    void forEach(F visit) const
    {
        Node *n = m_root;
        while (n && !n->isLeaf)
            n = n->m_children.front();
        for (; n; n = n->next)
            for (size_t i = 0; i < n->m_keys.size(); ++i)
                visit(n->m_keys[i], n->m_values[i]);
    }

    // call visit(key, value) for every entry with lo <= key <= hi
    template <class F>
    void scan(const Key_t &lo, const Key_t &hi, F visit) const
    {
        for (Node *n = findLeaf(lo); n; n = n->next)
            for (size_t i = 0; i < n->m_keys.size(); ++i)
            {
                if (n->m_keys[i] > hi)
                    return;
                if (n->m_keys[i] >= lo)
                    visit(n->m_keys[i], n->m_values[i]);
            }
    }

    void printLeaves() const
    {
        Node *n = m_root;
        while (n && !n->isLeaf)
            n = n->m_children.front();
        for (; n; n = n->next)
        {
            for (auto &k : n->m_keys)
                std::cout << k << ' ';
            std::cout << "| ";
        }
        std::cout << '\n';
    }
};

inline bool BPlusTree::insert(const Key_t &k, const Value_t &v)
{
    if (!m_root)
    {
        m_root = Node::makeLeaf(k, v);
        ++m_size;
        return true;
    }

    SplitResult s = insertRec(m_root, k, v);
    if (s.m_right)
        m_root = Node::makeInternal(s.m_key, m_root, s.m_right);

    if (s.m_inserted)
        ++m_size;
    return s.m_inserted;
}

inline bool BPlusTree::erase(const Key_t &k)
{
    Node *n = findLeaf(k);
    if (!n)
        return false;

    auto it = std::lower_bound(n->m_keys.begin(), n->m_keys.end(), k);
    if (it == n->m_keys.end() || *it != k)
        return false;

    size_t pos = it - n->m_keys.begin();
    n->m_keys.erase(n->m_keys.begin() + pos);
    n->m_values.erase(n->m_values.begin() + pos);
    --m_size;
    return true;
}