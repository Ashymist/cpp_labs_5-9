#include <iostream>
#include <thread>
#include <atomic>
#include <memory>
#include <vector>
#include <chrono>
#include <mutex>

template<typename T>
class LockFreeStack {
private:
    struct Node {
        T value;
        Node* next;
        explicit Node(T val) : value(std::move(val)), next(nullptr) {}
    };

    std::atomic<Node*> head_{nullptr};

    std::atomic<Node*> to_delete_{nullptr};

    void pending_delete(Node* node) {
        node->next = to_delete_.load(std::memory_order_relaxed);
        while (!to_delete_.compare_exchange_weak(node->next, node,
                                                  std::memory_order_release,
                                                  std::memory_order_relaxed)) {}
    }

public:
    ~LockFreeStack() {

        while (Node* node = head_.load()) {
            head_.store(node->next);
            delete node;
        }

        while (Node* node = to_delete_.load()) {
            to_delete_.store(node->next);
            delete node;
        }
    }

    void push(T value) {
        Node* new_node = new Node(std::move(value));
        new_node->next = head_.load(std::memory_order_relaxed);

        while (!head_.compare_exchange_weak(new_node->next, new_node,
                                             std::memory_order_release,
                                             std::memory_order_relaxed)) {

        }
    }

    std::shared_ptr<T> pop() {
        Node* old_head = head_.load(std::memory_order_acquire);
        while (old_head) {
            if (head_.compare_exchange_weak(old_head, old_head->next,
                                             std::memory_order_release,
                                             std::memory_order_acquire)) {
                auto result = std::make_shared<T>(std::move(old_head->value));

                pending_delete(old_head);
                return result;
            }
        }
        return nullptr;
    }

    std::shared_ptr<T> top() const {
        Node* node = head_.load(std::memory_order_acquire);
        if (!node) return nullptr;
        return std::make_shared<T>(node->value);
    }

    bool empty() const {
        return head_.load(std::memory_order_acquire) == nullptr;
    }
};

std::mutex cout_mtx;
LockFreeStack<int> lf_stack;
std::atomic<int> push_count{0};
std::atomic<int> pop_count{0};

void pusher(int id, int n) {
    for (int i = 0; i < n; ++i) {
        lf_stack.push(id * 1000 + i);
        push_count.fetch_add(1, std::memory_order_relaxed);
    }
}

void popper(int id, int n) {
    int local_popped = 0;
    for (int i = 0; i < n; ++i) {
        std::shared_ptr<int> val;

        while (!(val = lf_stack.pop())) {
            std::this_thread::yield();
        }
        pop_count.fetch_add(1, std::memory_order_relaxed);
        ++local_popped;
    }
    std::lock_guard<std::mutex> lock(cout_mtx);
    std::cout << "[Потребитель " << id << "] извлечено " << local_popped << " элементов" << std::endl;
}

int main() {
    std::cout << "=== LockFreeStack: CAS, без мьютексов ===" << std::endl;

    std::cout << "\n[Тест 1] Последовательный push/pop:" << std::endl;
    {
        LockFreeStack<std::string> s;
        s.push("первый");
        s.push("второй");
        s.push("третий");

        while (!s.empty()) {
            auto v = s.pop();
            if (v) std::cout << "  pop -> " << *v << std::endl;
        }
    }

    std::cout << "\n[Тест 2] Параллельный тест (4 продюсера + 4 потребителя):" << std::endl;
    {
        const int THREADS = 4;
        const int OPS = 500;

        std::vector<std::thread> threads;
        for (int i = 0; i < THREADS; ++i)
            threads.emplace_back(pusher, i + 1, OPS);
        for (int i = 0; i < THREADS; ++i)
            threads.emplace_back(popper, i + 1, OPS);

        for (auto& t : threads) t.join();
    }

    std::cout << "Всего push: " << push_count.load() << std::endl;
    std::cout << "Всего pop:  " << pop_count.load() << std::endl;
    std::cout << "Стек пуст: " << (lf_stack.empty() ? "Да" : "Нет") << std::endl;

    return 0;
}
