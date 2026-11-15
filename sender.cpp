#include <iostream>
#include <fstream>
#include <string>
#include <cstring>
#include <fcntl.h>
#include <semaphore.h>
#include <unistd.h>
#include "common.h"

int main(int argc, char* argv[]) {
    if (argc < 2) {
        std::cerr << "Использование: " << argv[0] << " <имя_файла>\n";
        return 1;
    }

    std::string filename = argv[1];

    std::fstream check_file(filename, std::ios::binary | std::ios::in | std::ios::out);
    if (!check_file) {
        std::cerr << "Ошибка открытия файла: " << filename << "\n";
        return 1;
    }
    check_file.close();

    sem_t* mutex_sem = sem_open(SEM_MUTEX_NAME, 0);
    sem_t* empty_sem = sem_open(SEM_EMPTY_NAME, 0);
    sem_t* full_sem  = sem_open(SEM_FULL_NAME,  0);
    sem_t* ready_sem = sem_open(SEM_READY_NAME, 0);

    if (mutex_sem == SEM_FAILED || empty_sem == SEM_FAILED || full_sem == SEM_FAILED || ready_sem == SEM_FAILED) {
        perror("sem_open");
        return 1;
    }

    sem_post(ready_sem);
    std::cout << "[Sender PID " << getpid() << "] Готов к работе. Файл: " << filename << "\n";

    while (true) {
        std::cout << "\n[Sender] Выберите действие (1 - отправить сообщение, 0 - выход): ";
        int cmd;
        if (!(std::cin >> cmd)) break;

        if (cmd == 0) {
            break;
        } else if (cmd == 1) {
            std::string input;
            std::cout << "Введите сообщение (до 19 символов): ";
            std::cin.ignore();
            std::getline(std::cin, input);

            if (input.length() >= MAX_MSG_LEN) {
                std::cout << "Сообщение слишком длинное, оно будет обрезано до 19 символов.\n";
                input = input.substr(0, MAX_MSG_LEN - 1);
            }

            Message msg{};
            std::strncpy(msg.text, input.c_str(), MAX_MSG_LEN - 1);
            msg.text[MAX_MSG_LEN - 1] = '\0';

            std::cout << "Ожидание свободного места в файле (если файл заполнен)...\n";
            sem_wait(empty_sem);
            sem_wait(mutex_sem);

            std::fstream file(filename, std::ios::binary | std::ios::in | std::ios::out);
            FileHeader current_header{};
            file.read(reinterpret_cast<char*>(&current_header), sizeof(FileHeader));

            std::streamoff offset = sizeof(FileHeader) + current_header.tail * sizeof(Message);
            file.seekp(offset, std::ios::beg);
            file.write(reinterpret_cast<const char*>(&msg), sizeof(Message));

            current_header.tail = (current_header.tail + 1) % current_header.capacity;
            file.seekp(0, std::ios::beg);
            file.write(reinterpret_cast<const char*>(&current_header), sizeof(FileHeader));
            file.close();

            sem_post(mutex_sem);
            sem_post(full_sem);

            std::cout << "Сообщение успешно отправлено!\n";
        } else {
            std::cout << "Неизвестная команда.\n";
        }
    }

    sem_close(mutex_sem);
    sem_close(empty_sem);
    sem_close(full_sem);
    sem_close(ready_sem);

    std::cout << "Sender завершил работу.\n";
    return 0;
}
