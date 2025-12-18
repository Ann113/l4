#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <thread>
#include <chrono>
#include <mutex>
#include <locale>
#include <codecvt>
using namespace std;
struct Student {
    string fullName;
    string faculty;
    string group;
    string gender;
    string exercise;
    int repetitions;
};

mutex mtx;

void processTop5(const vector<Student>& students, const string& targetFaculty, 
                 const string& targetExercise, const string& gender, vector<Student>& result) {
    vector<Student> filtered;
    
    for (const auto& student : students) {
        if (student.faculty == targetFaculty && 
            student.exercise == targetExercise && 
            student.gender == gender) {
            filtered.push_back(student);
        }
    }
    
    sort(filtered.begin(), filtered.end(), 
              [](const Student& a, const Student& b) {
                  return a.repetitions > b.repetitions;
              });
    
    lock_guard<std::mutex> lock(mtx);
    size_t count = std::min(filtered.size(), size_t(5));
    for (size_t i = 0; i < count; ++i) {
        result.push_back(filtered[i]);
    }
}

int main() {
    locale::global(locale(""));
    
    int n;
    cout << "Введите количество студентов: ";
    cin >> n;
    cin.ignore();
    
    vector<Student> students(n);
    
    for (int i = 0; i < n; ++i) {
        cout << "\nСтудент " << i + 1 << ":\n";
        cout << "ФИО: ";
        getline(cin, students[i].fullName);
        cout << "Факультет: ";
        getline(cin, students[i].faculty);
        cout << "Группа: ";
        getline(cin, students[i].group);
        cout << "Пол (М/Ж): ";
        getline(cin, students[i].gender);
        cout << "Упражнение: ";
        getline(cin, students[i].exercise);
        cout << "Количество повторений: ";
        cin >> students[i].repetitions;
        cin.ignore();
    }
    
    string targetFaculty, targetExercise;
    cout << "\nВведите целевой факультет: ";
    getline(cin, targetFaculty);
    cout << "Введите целевое упражнение: ";
    getline(cin, targetExercise);
    
    int numThreads;
    cout << "Введите количество потоков: ";
    cin >> numThreads;
    
    // Однопоточная обработка
    auto startSingle = chrono::high_resolution_clock::now();
    
    vector<Student> topMenSingle, topWomenSingle;
    processTop5(students, targetFaculty, targetExercise, "М", topMenSingle);
    processTop5(students, targetFaculty, targetExercise, "Ж", topWomenSingle);
    
    auto endSingle = chrono::high_resolution_clock::now();
    auto durationSingle = chrono::duration_cast<chrono::milliseconds>(endSingle - startSingle);
    
    // Многопоточная обработка
    auto startMulti = chrono::high_resolution_clock::now();
    
    vector<Student> topMenMulti, topWomenMulti;
    vector<thread> threads;
    
    if (numThreads == 2) {
        threads.emplace_back(processTop5, ref(students), targetFaculty, targetExercise, "М", ref(topMenMulti));
        threads.emplace_back(processTop5, ref(students), targetFaculty, targetExercise, "Ж", ref(topWomenMulti));
    } else if (numThreads == 1) {
        processTop5(students, targetFaculty, targetExercise, "М", topMenMulti);
        processTop5(students, targetFaculty, targetExercise, "Ж", topWomenMulti);
    } else {
        // Распределение данных между потоками
        size_t chunkSize = students.size() / numThreads;
        
        for (int i = 0; i < numThreads; ++i) {
            size_t start = i * chunkSize;
            size_t end = (i == numThreads - 1) ? students.size() : start + chunkSize;
            vector<Student> chunk(students.begin() + start, students.begin() + end);
            
            threads.emplace_back([&, chunk, i, targetFaculty, targetExercise]() {
                vector<Student> men, women;
                processTop5(chunk, targetFaculty, targetExercise, "М", men);
                processTop5(chunk, targetFaculty, targetExercise, "Ж", women);
                
                lock_guard<std::mutex> lock(mtx);
                topMenMulti.insert(topMenMulti.end(), men.begin(), men.end());
                topWomenMulti.insert(topWomenMulti.end(), women.begin(), women.end());
            });
        }
    }
    
    for (auto& thread : threads) {
        thread.join();
    }
    
    // Сортировка и выбор топ-5 для многопоточного результата
    if (numThreads > 2) {
        sort(topMenMulti.begin(), topMenMulti.end(), 
                  [](const Student& a, const Student& b) {
                      return a.repetitions > b.repetitions;
                  });
        sort(topWomenMulti.begin(), topWomenMulti.end(), 
                  [](const Student& a, const Student& b) {
                      return a.repetitions > b.repetitions;
                  });
        if (topMenMulti.size() > 5) topMenMulti.resize(5);
        if (topWomenMulti.size() > 5) topWomenMulti.resize(5);
    }
    
    auto endMulti = chrono::high_resolution_clock::now();
    auto durationMulti = chrono::duration_cast<chrono::milliseconds>(endMulti - startMulti);
    
    // Вывод результатов
    cout << "\nРЕЗУЛЬТАТЫ\n";
    
    cout << "\nТОП-5 мужчин (" << targetFaculty << ", " << targetExercise << "):\n";
    for (size_t i = 0; i < topMenSingle.size(); ++i) {
        cout << i + 1 << ". " << topMenSingle[i].fullName 
                  << " (" << topMenSingle[i].group << ") - " 
                  << topMenSingle[i].repetitions << " повторений\n";
    }
    
    cout << "\nТОП-5 женщин (" << targetFaculty << ", " << targetExercise << "):\n";
    for (size_t i = 0; i < topWomenSingle.size(); ++i) {
        cout << i + 1 << ". " << topWomenSingle[i].fullName 
                  << " (" << topWomenSingle[i].group << ") - " 
                  << topWomenSingle[i].repetitions << " повторений\n";
    }
    
    cout << "\nВРЕМЯ ВЫПОЛНЕНИЯ\n";
    cout << "Без многопоточности: " << durationSingle.count() << " мс\n";
    cout << "С многопоточностью (" << numThreads << " потоков): " << durationMulti.count() << " мс\n";
    
    return 0;
}