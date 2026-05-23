#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <queue>
#include <future>
#include <string>
#include <chrono>

class AsyncEventQueue {
public:

    void push(const std::string& event) {
        {
            std::lock_guard<std::mutex> lock(mtx_);
            events_.push(event);
        }
        cv_.notify_one();
    }

    std::future<std::string> wait() {
        return std::async(std::launch::async, [this]() -> std::string {
            std::unique_lock<std::mutex> lock(mtx_);
            cv_.wait(lock, [this] { return !events_.empty(); });
            std::string event = events_.front();
            events_.pop();
            return event;
        });
    }

    size_t size() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return events_.size();
    }

    bool empty() const {
        std::lock_guard<std::mutex> lock(mtx_);
        return events_.empty();
    }

private:
    mutable std::mutex        mtx_;
    std::condition_variable   cv_;
    std::queue<std::string>   events_;
};

int main() {
    AsyncEventQueue eventQueue;

    eventQueue.push("Событие: запуск системы");
    eventQueue.push("Событие: пользователь вошёл");
    eventQueue.push("Событие: данные загружены");

    std::cout << "Размер очереди после push: " << eventQueue.size() << std::endl;
    std::cout << "Очередь пуста? " << (eventQueue.empty() ? "Да" : "Нет") << std::endl;

    std::cout << "\n--- Извлечение событий ---" << std::endl;

    for (int i = 0; i < 3; ++i) {
        std::future<std::string> futureEvent = eventQueue.wait();
        std::cout << "Получено: " << futureEvent.get() << std::endl;
    }

    std::cout << "\nРазмер очереди после извлечения: " << eventQueue.size() << std::endl;

    std::cout << "Очередь пуста? " << (eventQueue.empty() ? "Да" : "Нет") << std::endl;

    std::cout << "\n--- Демонстрация асинхронного ожидания ---" << std::endl;
    auto future = eventQueue.wait();

    std::thread producer([&]() {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        eventQueue.push("Событие: отложенное сообщение!");
    });

    std::cout << "Ожидаем отложенное событие..." << std::endl;
    std::cout << "Получено: " << future.get() << std::endl;

    producer.join();
    return 0;
}
