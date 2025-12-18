#include <iostream>
#include <mutex>
#include <thread>
#include <vector>
#include <chrono>
#include <string>
#include <condition_variable>
#include <atomic>
#include <random>

using namespace std;

class DiningPhilosophersWithWaiter {
private:
    int id;
    int rightFork;
    int leftFork;
    string name;
    
    static mutex consoleMutex;
    static condition_variable waiterCV;
    static mutex waiterMutex;
    static vector<bool> availableForks;
    static const vector<string> philosopherNames;
    static atomic<int> totalMealsEaten;
    
public:
    DiningPhilosophersWithWaiter(int id, int rightFork, int leftFork)
        : id(id), rightFork(rightFork), leftFork(leftFork) {
        name = philosopherNames[id];
    }
    
    void dine() {
        random_device rd;
        mt19937 gen(rd());
        uniform_int_distribution<> thinkDist(1000, 3000);
        uniform_int_distribution<> eatDist(2000, 4000);
        
        // Каждый философ поест 3 раза
        for (int mealCount = 1; mealCount <= 3; ++mealCount) {
            // Фаза размышлений
            {
                lock_guard<mutex> lock(consoleMutex);
                cout << name << " размышляет о жизни (размышление #" << mealCount << ")." << endl;
            }
            this_thread::sleep_for(chrono::milliseconds(thinkDist(gen)));
            
            // Иногда философ может отказаться от еды (10% chance)
            if (gen() % 10 == 0) {
                lock_guard<mutex> lock(consoleMutex);
                cout << name << " пропускает трапезу." << endl;
                continue;
            }
            
            // Запрос вилок у официанта
            {
                unique_lock<mutex> waiterLock(waiterMutex);
                waiterCV.wait(waiterLock, [this]() {
                    return availableForks[leftFork] && availableForks[rightFork];
                });
                
                // Забираем вилки
                availableForks[leftFork] = false;
                availableForks[rightFork] = false;
                
                {
                    lock_guard<mutex> consoleLock(consoleMutex);
                    cout << "Официант выдал " << name << " вилки " 
                         << leftFork << " и " << rightFork << endl;
                    cout << name << " приступает к трапезе (приём пищи #" << mealCount << ")." << endl;
                }
            }
            
            // Фаза еды
            this_thread::sleep_for(chrono::milliseconds(eatDist(gen)));
            totalMealsEaten++;
            
            // Возврат вилок
            {
                lock_guard<mutex> waiterLock(waiterMutex);
                availableForks[leftFork] = true;
                availableForks[rightFork] = true;
                
                {
                    lock_guard<mutex> consoleLock(consoleMutex);
                    cout << name << " закончил есть и вернул вилки " 
                         << leftFork << " и " << rightFork << " официанту." << endl;
                    cout << "Всего приёмов пищи завершено: " << totalMealsEaten << endl;
                }
            }
            
            // Уведомляем всех ожидающих философов
            waiterCV.notify_all();
        }
        
        // Философ завершил все трапезы
        {
            lock_guard<mutex> lock(consoleMutex);
            cout << name << " завершил ужин и покидает стол." << endl;
        }
    }
    
    static void printInitialState() {
        lock_guard<mutex> lock(consoleMutex);
        cout << "Ужин начинается!" << endl;
        cout << "Философы за столом: ";
        for (const auto& name : philosopherNames) {
            cout << name << " ";
        }
        cout << endl;
        cout << "Каждый философ поест 3 раза (если не пропустит)." << endl << endl;
    }
    
    // Геттеры для доступа к приватным статическим членам
    static int getTotalMeals() {
        return totalMealsEaten;
    }
    
    static void printFinalReport() {
        lock_guard<mutex> lock(consoleMutex);
        cout << endl << "Ужин завершён!" << endl;
        cout << "Всего было совершено " << totalMealsEaten 
             << " приёмов пищи." << endl;
    }
};

// Статические члены класса
mutex DiningPhilosophersWithWaiter::consoleMutex;
condition_variable DiningPhilosophersWithWaiter::waiterCV;
mutex DiningPhilosophersWithWaiter::waiterMutex;
vector<bool> DiningPhilosophersWithWaiter::availableForks(5, true);
atomic<int> DiningPhilosophersWithWaiter::totalMealsEaten(0);

const vector<string> DiningPhilosophersWithWaiter::philosopherNames = {
    "Вася", "Петя", "Ваня", "Толя", "Федя"
};

int main() {
    // Выводим начальное состояние
    DiningPhilosophersWithWaiter::printInitialState();
    
    // Создаём философов
    vector<thread> philosophers;
    const int PHILOSOPHER_COUNT = 5;
    
    for (int i = 0; i < PHILOSOPHER_COUNT; i++) {
        // Правая вилка: (i+1) % 5, Левая вилка: i
        philosophers.emplace_back(
            &DiningPhilosophersWithWaiter::dine,
            DiningPhilosophersWithWaiter(i, (i + 1) % PHILOSOPHER_COUNT, i)
        );
    }
    
    // Ждём завершения всех потоков
    for (auto& philosopher : philosophers) {
        philosopher.join();
    }
    
    // Итоговый вывод через публичный метод класса
    DiningPhilosophersWithWaiter::printFinalReport();
    
    return 0;
}