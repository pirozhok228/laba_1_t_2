#include <algorithm>
#include <cstddef>
#include <functional>
#include <iostream>
#include <memory>
#include <ostream>
#include <random>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

template <typename T, typename Order>
class BinaryHeap {
public:
    explicit BinaryHeap(Order order = Order()) : order_(std::move(order)) {}

    void push(const T& value) {
        data_.push_back(value);
        siftUp(data_.size() - 1);
    }

    void push(T&& value) {
        data_.push_back(std::move(value));
        siftUp(data_.size() - 1);
    }

    const T& top() const {
        if (data_.empty()) {
            throw std::out_of_range("BinaryHeap::top: heap is empty");
        }
        return data_.front();
    }

    T extract() {
        if (data_.empty()) {
            throw std::out_of_range("BinaryHeap::extract: heap is empty");
        }
        T result = std::move(data_.front());
        if (data_.size() > 1) {
            data_.front() = std::move(data_.back());
        }
        data_.pop_back();
        if (!data_.empty()) {
            siftDown(0);
        }
        return result;
    }

    std::size_t size() const { return data_.size(); }
    bool empty() const { return data_.empty(); }

    bool isValid() const {
        for (std::size_t i = 1; i < data_.size(); ++i) {
            if (order_(data_[i], data_[(i - 1) / 2])) {
                return false;
            }
        }
        return true;
    }

private:
    void siftUp(std::size_t i) {
        while (i > 0) {
            const std::size_t parent = (i - 1) / 2;
            if (!order_(data_[i], data_[parent])) {
                break;
            }
            std::swap(data_[i], data_[parent]);
            i = parent;
        }
    }

    void siftDown(std::size_t i) {
        const std::size_t n = data_.size();
        for (;;) {
            const std::size_t left = 2 * i + 1;
            const std::size_t right = left + 1;
            std::size_t best = i;
            if (left < n && order_(data_[left], data_[best])) {
                best = left;
            }
            if (right < n && order_(data_[right], data_[best])) {
                best = right;
            }
            if (best == i) {
                break;
            }
            std::swap(data_[i], data_[best]);
            i = best;
        }
    }

    std::vector<T> data_;
    Order order_;
};

class Task {
public:
    Task(int id, std::string title, int priority, int deadline)
        : id_(id), title_(std::move(title)), priority_(priority), deadline_(deadline) {
        if (id_ <= 0) {
            throw std::invalid_argument("Task: id must be positive");
        }
        if (title_.empty()) {
            throw std::invalid_argument("Task: title must not be empty");
        }
    }

    int id() const { return id_; }
    const std::string& title() const { return title_; }
    int priority() const { return priority_; }
    int deadline() const { return deadline_; }

private:
    int id_;
    std::string title_;
    int priority_;
    int deadline_;
};

inline std::ostream& operator<<(std::ostream& os, const Task& t) {
    return os << "#" << t.id() << " \"" << t.title() << "\" (priority " << t.priority()
              << ", deadline: day " << t.deadline() << ")";
}

struct HigherPriorityFirst {
    bool operator()(const Task& a, const Task& b) const {
        if (a.priority() != b.priority()) {
            return a.priority() > b.priority();
        }
        return a.id() < b.id();
    }
};

struct EarlierDeadlineFirst {
    bool operator()(const Task& a, const Task& b) const {
        if (a.deadline() != b.deadline()) {
            return a.deadline() < b.deadline();
        }
        return a.id() < b.id();
    }
};

class TaskScheduler {
public:
    using Rule = std::function<bool(const Task&, const Task&)>;

    explicit TaskScheduler(Rule rule) : rule_(std::move(rule)), queue_(rule_) {
        requireRule(rule_);
    }

    void add(Task task) {
        if (!ids_.insert(task.id()).second) {
            throw std::invalid_argument("TaskScheduler: a task with this id is already pending");
        }
        queue_.push(std::move(task));
    }

    const Task& peekNext() const {
        requirePending();
        return queue_.top();
    }

    Task runNext() {
        requirePending();
        Task task = queue_.extract();
        ids_.erase(task.id());
        return task;
    }

    template <typename Executor>
    void runAll(Executor&& executor) {
        while (hasPending()) {
            executor(runNext());
        }
    }

    std::size_t pendingCount() const { return queue_.size(); }
    bool hasPending() const { return !queue_.empty(); }

    void changeRule(Rule newRule) {
        requireRule(newRule);
        std::vector<Task> tasks;
        tasks.reserve(queue_.size());
        while (!queue_.empty()) {
            tasks.push_back(queue_.extract());
        }
        rule_ = std::move(newRule);
        queue_ = Queue(rule_);
        for (Task& t : tasks) {
            queue_.push(std::move(t));
        }
    }

private:
    using Queue = BinaryHeap<Task, Rule>;

    static void requireRule(const Rule& rule) {
        if (!rule) {
            throw std::invalid_argument("TaskScheduler: ordering rule is not set");
        }
    }

    void requirePending() const {
        if (!hasPending()) {
            throw std::logic_error("TaskScheduler: no pending tasks");
        }
    }

    Rule rule_;
    Queue queue_;
    std::unordered_set<int> ids_;
};

namespace tests {

inline int& passed() { static int n = 0; return n; }
inline int& failed() { static int n = 0; return n; }

inline void check(bool condition, const char* expr, int line) {
    if (condition) {
        ++passed();
    } else {
        ++failed();
        std::cout << "  [FAIL] line " << line << ": " << expr << "\n";
    }
}

#define CHECK(expr) ::tests::check((expr), #expr, __LINE__)

#define CHECK_THROWS(ExceptionType, expr)                                   \
    do {                                                                    \
        bool thrown_ = false;                                               \
        try { (void)(expr); } catch (const ExceptionType&) { thrown_ = true; } \
        ::tests::check(thrown_, #expr " throws " #ExceptionType, __LINE__); \
    } while (false)

inline void testHeapEmpty() {
    BinaryHeap<int, std::less<int>> h;
    CHECK(h.empty());
    CHECK(h.size() == 0);
    CHECK(h.isValid());
    CHECK_THROWS(std::out_of_range, h.top());
    CHECK_THROWS(std::out_of_range, h.extract());
}

inline void testHeapSingleElement() {
    BinaryHeap<int, std::less<int>> h;
    h.push(42);
    CHECK(!h.empty());
    CHECK(h.size() == 1);
    CHECK(h.top() == 42);
    CHECK(h.extract() == 42);
    CHECK(h.empty());
    CHECK(h.isValid());
}

inline void testHeapMinOrder() {
    BinaryHeap<int, std::less<int>> h;
    for (int v : {5, 3, 8, 1, 9, 2, 7}) {
        h.push(v);
        CHECK(h.isValid());
    }
    CHECK(h.size() == 7);
    CHECK(h.top() == 1);
    CHECK(h.size() == 7);
    std::vector<int> out;
    while (!h.empty()) {
        out.push_back(h.extract());
        CHECK(h.isValid());
    }
    CHECK((out == std::vector<int>{1, 2, 3, 5, 7, 8, 9}));
}

inline void testHeapMaxOrder() {
    BinaryHeap<int, std::greater<int>> h;
    for (int v : {5, 3, 8, 1, 9}) h.push(v);
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.extract());
    CHECK((out == std::vector<int>{9, 8, 5, 3, 1}));
}

inline void testHeapDuplicatesAndEquivalent() {
    BinaryHeap<int, std::less<int>> h;
    for (int v : {4, 4, 1, 4, 1}) h.push(v);
    std::vector<int> out;
    while (!h.empty()) out.push_back(h.extract());
    CHECK((out == std::vector<int>{1, 1, 4, 4, 4}));

    auto byLength = [](const std::string& a, const std::string& b) { return a.size() < b.size(); };
    BinaryHeap<std::string, decltype(byLength)> hs(byLength);
    for (const char* s : {"ccc", "a", "bb", "b", "dd"}) hs.push(s);
    std::vector<std::string> res;
    while (!hs.empty()) res.push_back(hs.extract());
    CHECK(res.size() == 5);
    CHECK(res[0].size() == 1 && res[1].size() == 1);
    CHECK(res[2].size() == 2 && res[3].size() == 2);
    CHECK(res[4] == "ccc");
}

inline void testHeapInterleaved() {
    BinaryHeap<int, std::less<int>> h;
    h.push(10);
    h.push(5);
    CHECK(h.extract() == 5);
    h.push(1);
    h.push(7);
    CHECK(h.extract() == 1);
    CHECK(h.extract() == 7);
    CHECK(h.extract() == 10);
    CHECK(h.empty());
    h.push(3);
    CHECK(h.top() == 3);
    CHECK(h.isValid());
}

inline void testHeapRandomAgainstSort() {
    std::mt19937 gen(12345);
    std::uniform_int_distribution<int> dist(-100, 100);
    BinaryHeap<int, std::less<int>> h;
    std::vector<int> ref;
    for (int i = 0; i < 500; ++i) {
        int v = dist(gen);
        h.push(v);
        ref.push_back(v);
    }
    CHECK(h.isValid());
    std::sort(ref.begin(), ref.end());
    bool same = true;
    for (int expected : ref) {
        if (h.extract() != expected) same = false;
    }
    CHECK(same);
    CHECK(h.empty());
}

inline void testHeapMoveOnlyType() {

    auto byValue = [](const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) {
        return *a < *b;
    };
    BinaryHeap<std::unique_ptr<int>, decltype(byValue)> h(byValue);
    h.push(std::make_unique<int>(3));
    h.push(std::make_unique<int>(1));
    h.push(std::make_unique<int>(2));
    CHECK(*h.top() == 1);
    auto first = h.extract();
    CHECK(*first == 1);
    CHECK(*h.extract() == 2);
    CHECK(*h.extract() == 3);
}

inline Task makeTask(int id, int priority, int deadline) {
    return Task(id, "task" + std::to_string(id), priority, deadline);
}

inline void testTaskValidation() {
    CHECK_THROWS(std::invalid_argument, Task(0, "x", 1, 1));
    CHECK_THROWS(std::invalid_argument, Task(-5, "x", 1, 1));
    CHECK_THROWS(std::invalid_argument, Task(1, "", 1, 1));
    Task t(7, "ok", 2, 9);
    CHECK(t.id() == 7 && t.title() == "ok" && t.priority() == 2 && t.deadline() == 9);
}

inline void testSchedulerEmpty() {
    TaskScheduler s{HigherPriorityFirst{}};
    CHECK(!s.hasPending());
    CHECK(s.pendingCount() == 0);
    CHECK_THROWS(std::logic_error, s.peekNext());
    CHECK_THROWS(std::logic_error, s.runNext());
    int calls = 0;
    s.runAll([&](const Task&) { ++calls; });
    CHECK(calls == 0);
}

inline void testSchedulerNullRule() {
    CHECK_THROWS(std::invalid_argument, TaskScheduler(TaskScheduler::Rule{}));
    TaskScheduler s{HigherPriorityFirst{}};
    CHECK_THROWS(std::invalid_argument, s.changeRule(TaskScheduler::Rule{}));

    s.add(makeTask(1, 1, 1));
    s.add(makeTask(2, 9, 1));
    CHECK(s.peekNext().id() == 2);
}

inline void testSchedulerPriorityOrder() {
    TaskScheduler s{HigherPriorityFirst{}};
    s.add(makeTask(1, 2, 10));
    s.add(makeTask(2, 5, 12));
    s.add(makeTask(3, 4, 3));
    s.add(makeTask(4, 3, 8));
    s.add(makeTask(5, 1, 1));
    CHECK(s.pendingCount() == 5);
    CHECK(s.peekNext().id() == 2);
    CHECK(s.pendingCount() == 5);
    std::vector<int> ids;
    s.runAll([&](const Task& t) { ids.push_back(t.id()); });
    CHECK((ids == std::vector<int>{2, 3, 4, 1, 5}));
    CHECK(!s.hasPending());
}

inline void testSchedulerDeadlineOrder() {
    TaskScheduler s{EarlierDeadlineFirst{}};
    s.add(makeTask(1, 2, 10));
    s.add(makeTask(2, 5, 12));
    s.add(makeTask(3, 4, 3));
    s.add(makeTask(4, 3, 8));
    s.add(makeTask(5, 1, 1));
    std::vector<int> ids;
    s.runAll([&](const Task& t) { ids.push_back(t.id()); });
    CHECK((ids == std::vector<int>{5, 3, 4, 1, 2}));
}

inline void testSchedulerTieBreakById() {
    TaskScheduler s{HigherPriorityFirst{}};
    s.add(makeTask(3, 5, 1));
    s.add(makeTask(1, 5, 1));
    s.add(makeTask(2, 5, 1));
    CHECK(s.runNext().id() == 1);
    CHECK(s.runNext().id() == 2);
    CHECK(s.runNext().id() == 3);
}

inline void testSchedulerRunNextRemoves() {
    TaskScheduler s{HigherPriorityFirst{}};
    s.add(makeTask(1, 1, 1));
    s.add(makeTask(2, 2, 1));
    Task t = s.runNext();
    CHECK(t.id() == 2);
    CHECK(s.pendingCount() == 1);
    CHECK(s.peekNext().id() == 1);
}

inline void testSchedulerDuplicateIds() {
    TaskScheduler s{HigherPriorityFirst{}};
    s.add(makeTask(1, 1, 1));
    CHECK_THROWS(std::invalid_argument, s.add(makeTask(1, 9, 9)));
    CHECK(s.pendingCount() == 1);
    s.runNext();
    s.add(makeTask(1, 3, 3));
    CHECK(s.pendingCount() == 1);
}

inline void testSchedulerChangeRule() {
    TaskScheduler s{HigherPriorityFirst{}};
    s.add(makeTask(1, 2, 10));
    s.add(makeTask(2, 5, 12));
    s.add(makeTask(3, 4, 3));
    CHECK(s.peekNext().id() == 2);
    s.changeRule(EarlierDeadlineFirst{});
    CHECK(s.pendingCount() == 3);
    CHECK(s.peekNext().id() == 3);
    s.changeRule(HigherPriorityFirst{});
    CHECK(s.peekNext().id() == 2);
    s.changeRule(EarlierDeadlineFirst{});
    std::vector<int> ids;
    s.runAll([&](const Task& t) { ids.push_back(t.id()); });
    CHECK((ids == std::vector<int>{3, 1, 2}));

    s.changeRule(HigherPriorityFirst{});
    CHECK(!s.hasPending());
    s.add(makeTask(8, 1, 1));
    CHECK(s.peekNext().id() == 8);
}

inline void testSchedulerCustomLambdaRule() {

    TaskScheduler s{[](const Task& a, const Task& b) {
        if (a.title().size() != b.title().size()) return a.title().size() < b.title().size();
        return a.id() < b.id();
    }};
    s.add(Task(1, "a very long title", 1, 1));
    s.add(Task(2, "sh", 1, 1));
    CHECK(s.peekNext().id() == 2);
}

inline bool runAll() {
    struct Case { const char* name; void (*fn)(); };
    const Case cases[] = {
        {"Heap: empty", testHeapEmpty},
        {"Heap: single element", testHeapSingleElement},
        {"Heap: ascending order", testHeapMinOrder},
        {"Heap: descending order (different rule)", testHeapMaxOrder},
        {"Heap: duplicates and equivalent elements", testHeapDuplicatesAndEquivalent},
        {"Heap: interleaved push/extract", testHeapInterleaved},
        {"Heap: random data vs std::sort", testHeapRandomAgainstSort},
        {"Heap: move-only type", testHeapMoveOnlyType},
        {"Task: validation", testTaskValidation},
        {"Scheduler: empty", testSchedulerEmpty},
        {"Scheduler: null rule", testSchedulerNullRule},
        {"Scheduler: priority order", testSchedulerPriorityOrder},
        {"Scheduler: deadline order", testSchedulerDeadlineOrder},
        {"Scheduler: ties broken by id", testSchedulerTieBreakById},
        {"Scheduler: runNext removes the task", testSchedulerRunNextRemoves},
        {"Scheduler: id uniqueness", testSchedulerDuplicateIds},
        {"Scheduler: rule change", testSchedulerChangeRule},
        {"Scheduler: custom lambda rule", testSchedulerCustomLambdaRule},
    };
    for (const Case& c : cases) {
        const int before = failed();
        c.fn();
        std::cout << (failed() == before ? "[ OK ] " : "[FAIL] ") << c.name << "\n";
    }
    std::cout << "\nChecks passed: " << passed() << ", failed: " << failed() << "\n";
    return failed() == 0;
}

}

namespace {

std::vector<Task> sampleTasks() {
    return {
        Task(1, "Write report", 2, 10),
        Task(2, "Fix bug", 5, 12),
        Task(3, "Prepare release", 4, 3),
        Task(4, "Code review", 3, 8),
        Task(5, "Answer email", 1, 1),
    };
}

void fill(TaskScheduler& s) {
    for (const Task& t : sampleTasks()) {
        s.add(t);
    }
}

void demo() {
    std::cout << "\n=== Demo ===\n";

    std::cout << "\n--- Empty scheduler ---\n";
    TaskScheduler empty{HigherPriorityFirst{}};
    std::cout << "Pending tasks: " << empty.pendingCount() << "\n";
    try {
        empty.runNext();
    } catch (const std::logic_error& e) {
        std::cout << "Error on run: " << e.what() << "\n";
    }

    std::cout << "\n--- Rule 1: higher priority first ---\n";
    TaskScheduler byPriority{HigherPriorityFirst{}};
    fill(byPriority);
    std::cout << "Tasks added: " << byPriority.pendingCount() << "\n";
    std::cout << "Next (not removed): " << byPriority.peekNext() << "\n";
    std::cout << "Remaining: " << byPriority.pendingCount() << "\n";
    byPriority.runAll([](const Task& t) { std::cout << "Done: " << t << "\n"; });
    std::cout << "Remaining: " << byPriority.pendingCount() << "\n";

    std::cout << "\n--- Rule 2: earlier deadline first ---\n";
    TaskScheduler byDeadline{EarlierDeadlineFirst{}};
    fill(byDeadline);
    byDeadline.runAll([](const Task& t) { std::cout << "Done: " << t << "\n"; });

    std::cout << "\n--- Changing the rule on the fly ---\n";
    TaskScheduler s{HigherPriorityFirst{}};
    fill(s);
    std::cout << "Rule: priority. Next: " << s.peekNext() << "\n";
    std::cout << "Running two tasks:\n";
    for (int i = 0; i < 2; ++i) {
        std::cout << "  " << s.runNext() << "\n";
    }
    s.changeRule(EarlierDeadlineFirst{});
    std::cout << "Rule changed to deadline, " << s.pendingCount() << " task(s) pending.\n";
    std::cout << "Next: " << s.peekNext() << "\n";
    s.runAll([](const Task& t) { std::cout << "Done: " << t << "\n"; });
    std::cout << "Scheduler is empty: " << (s.hasPending() ? "no" : "yes") << "\n";
}

}

int main() {
    std::cout << "=== Automated tests ===\n";
    const bool ok = tests::runAll();
    if (!ok) {
        std::cout << "Tests failed, demo skipped.\n";
        return 1;
    }
    demo();
    return 0;
}