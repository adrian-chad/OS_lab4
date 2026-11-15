#pragma once

#include <cstddef>

constexpr size_t MAX_MSG_LEN = 20;

constexpr const char* SEM_MUTEX_NAME = "/ipc_ring_mutex";
constexpr const char* SEM_EMPTY_NAME = "/ipc_ring_empty";
constexpr const char* SEM_FULL_NAME  = "/ipc_ring_full";
constexpr const char* SEM_READY_NAME = "/ipc_ring_ready";

struct FileHeader {
    size_t capacity;
    size_t head;
    size_t tail;
};

struct Message {
    char text[MAX_MSG_LEN];
};
