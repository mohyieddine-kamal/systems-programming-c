#include <iostream>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <vector>

struct Moniteur {
    std::mutex mtx;
    std::condition_variable cond;
    int val;
    std::vector<std::thread> threads;
};

// ----- Incrémentation -----
void incr(Moniteur* m) {
    std::unique_lock<std::mutex> lock(m->mtx);
    m->val++;

    if (m->val == 10) {
        m->cond.notify_one();
    }
}

// ----- Thread Hello -----
void hello(Moniteur* m) {
    std::cout << "Hello world!" << std::endl;
    incr(m);
}

// ----- Attendre les 10 Hello -----
void attendre(Moniteur* m) {
    std::unique_lock<std::mutex> lock(m->mtx);

    while (m->val < 10) {
        m->cond.wait(lock);
    }
}

// ----- Thread Done -----
void done(Moniteur* m) {
    attendre(m);
    std::cout << "Done!" << std::endl;
}

// ----- Main -----
int main() {
    Moniteur* m = new Moniteur();
    m->val = 0;

    // Lancer thread Done en premier (il attendra)
    m->threads.emplace_back(done, m);

    // Lancer 10 threads Hello
    for (int i = 0; i < 10; i++) {
        m->threads.emplace_back(hello, m);
    }

    // Join
    for (auto& t : m->threads) {
        t.join();
    }

    delete m;
    return 0;
}
