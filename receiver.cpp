#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <cstring>
#include <cstdlib>
#include <unistd.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <semaphore.h>
#include "common.h"

int main() {
    std::string filename;
    int choice = 0;

    std::cout << "Выберите способ получения имени файла:\n";
    std::cout << "1 - ввести название файла с консоли\n";
    std::cout << "2 - получить название файла из переменной среды\n";
    std::cout << "Ваш выбор: ";
    std::cin >> choice;

    if (choice == 1) {
        std::cout << "Введите имя бинарного файла: ";
        std::cin >> filename;
    } else if (choice == 2) {
        const char* env_var_name = "KOMAR";
        const char* env_val = std::getenv(env_var_name);

        if (env_val == nullptr || std::strlen(env_val) == 0) {
            std::cerr << "Ошибка: переменная среды '" << env_var_name << "' не найдена или пуста.\n";
            return 1;
        }
        filename = env_val;
        std::cout << "Имя файла получено из переменной среды: " << filename << "\n";
    } else {
        std::cerr << "Ошибка: неверный пункт меню.\n";
        return 1;
    }

    size_t capacity = 0;
    std::cout << "Введите количество записей в файле: ";
    std::cin >> capacity;

    if (capacity == 0) {
        std::cerr << "Ошибка: размер файла должен быть больше 0.\n";
        return 1;
    }

    std::ofstream out(filename, std::ios::binary | std::ios::trunc);
    if (!out) {
        std::cerr << "Не удалось создать файл.\n";
        return 1;
    }

    FileHeader header{capacity, 0, 0};
    out.write(reinterpret_cast<const char*>(&header), sizeof(FileHeader));

    Message empty_msg{};
    for (size_t i = 0; i < capacity; ++i) {
        out.write(reinterpret_cast<const char*>(&empty_msg), sizeof(Message));
    }
    out.close();

    sem_unlink(SEM_MUTEX_NAME);
    sem_unlink(SEM_EMPTY_NAME);
    sem_unlink(SEM_FULL_NAME);
    sem_unlink(SEM_READY_NAME);

    sem_t* mutex_sem = sem_open(SEM_MUTEX_NAME, O_CREAT | O_EXCL, 0666, 1);
    sem_t* empty_sem = sem_open(SEM_EMPTY_NAME, O_CREAT | O_EXCL, 0666, static_cast<unsigned int>(capacity));
    sem_t* full_sem  = sem_open(SEM_FULL_NAME,  O_CREAT | O_EXCL, 0666, 0);
    sem_t* ready_sem = sem_open(SEM_READY_NAME, O_CREAT | O_EXCL, 0666, 0);

    if (mutex_sem == SEM_FAILED || empty_sem == SEM_FAILED || full_sem == SEM_FAILED || ready_sem == SEM_FAILED) {
        perror("sem_open");
        return 1;
    }

    int sender_count = 0;
    std::cout << "Введите количество процессов Sender: ";
    std::cin >> sender_count;

    std::vector<pid_t> pids;
    for (int i = 0; i < sender_count; ++i) {
        pid_t pid = fork();
        if (pid < 0) {
            perror("fork");
            return 1;
        } else if (pid == 0) {
            execlp("xterm", "xterm", "-e", "./sender", filename.c_str(), nullptr);
            perror("execlp");
            _exit(1);
        } else {
            pids.push_back(pid);
        }
    }

    std::cout << "Ожидание готовности всех процессов Sender...\n";
    for (int i = 0; i < sender_count; ++i) {
        sem_wait(ready_sem);
    }
    std::cout << "Все процессы Sender готовы к работе!\n";

    while (true) {
        std::cout << "\n[Receiver] Выберите действие (1 - прочитать сообщение, 0 - выход): ";
        int cmd;
        if (!(std::cin >> cmd)) break;

        if (cmd == 0) {
            break;
        } else if (cmd == 1) {
            std::cout << "Ожидание сообщения (если файл пуст)...\n";
            sem_wait(full_sem);
            sem_wait(mutex_sem);

            std::fstream file(filename, std::ios::binary | std::ios::in | std::ios::out);
            FileHeader current_header{};
            file.read(reinterpret_cast<char*>(&current_header), sizeof(FileHeader));

            std::streamoff offset = sizeof(FileHeader) + current_header.head * sizeof(Message);
            file.seekg(offset, std::ios::beg);

            Message msg{};
            file.read(reinterpret_cast<char*>(&msg), sizeof(Message));

            current_header.head = (current_header.head + 1) % current_header.capacity;
            file.seekp(0, std::ios::beg);
            file.write(reinterpret_cast<const char*>(&current_header), sizeof(FileHeader));
            file.close();

            sem_post(mutex_sem);
            sem_post(empty_sem);

            std::cout << "Получено сообщение: " << msg.text << "\n";
        } else {
            std::cout << "Неизвестная команда.\n";
        }
    }

    sem_close(mutex_sem);
    sem_close(empty_sem);
    sem_close(full_sem);
    sem_close(ready_sem);

    sem_unlink(SEM_MUTEX_NAME);
    sem_unlink(SEM_EMPTY_NAME);
    sem_unlink(SEM_FULL_NAME);
    sem_unlink(SEM_READY_NAME);

    std::cout << "Receiver завершил работу.\n";
    return 0;
}
