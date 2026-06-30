#ifndef QUEUE_H
#define QUEUE_H

#include <iostream>
#include <mutex>
#include <cassert>
#include <pthread.h>

using namespace std;

template<typename T>
class Queue {
private:
    struct Node {
        T value;
        Node* next;
    };

    Node* head;
    Node* tail;
    pthread_mutex_t head_lock, tail_lock;

public:
    Queue() {
        Node* tmp = new Node;
        tmp->next = nullptr;
        head = tail = tmp;
        pthread_mutex_init(&head_lock, NULL);
        pthread_mutex_init(&tail_lock, NULL);
    }

    ~Queue() {
        while (head != nullptr) {
            Node* tmp = head;
            head = head->next;
            delete tmp;
        }
        pthread_mutex_destroy(&head_lock);
        pthread_mutex_destroy(&tail_lock);
    }

    void enqueue(T value) {
        Node* tmp = new Node;
        assert(tmp != nullptr);
        tmp->value = value;
        tmp->next = nullptr;

        pthread_mutex_lock(&tail_lock);
        tail->next = tmp;
        tail = tmp;
        pthread_mutex_unlock(&tail_lock);
    }

    T dequeue() {
        pthread_mutex_lock(&head_lock);
        Node* tmp = head;
        Node* new_head = tmp->next;
        if (new_head == nullptr) {
            pthread_mutex_unlock(&head_lock);
            throw runtime_error("Queue was empty"); // Change return type and behavior accordingly
        }
        head = new_head;
        pthread_mutex_unlock(&head_lock);
        T dequeued_value = new_head->value;
        delete tmp;
        return dequeued_value;
    }

    bool isEmpty() {
        pthread_mutex_lock(&head_lock);
        bool empty = (head == tail);
        pthread_mutex_unlock(&head_lock);
        return empty;
    }

    void print() {
        pthread_mutex_lock(&head_lock);
        Node* current = head->next;
        while (current != nullptr) {
            cout << current->value << " ";
            current = current->next;
        }
        cout << endl;
        pthread_mutex_unlock(&head_lock);
    }
};

#endif // QUEUE_H
