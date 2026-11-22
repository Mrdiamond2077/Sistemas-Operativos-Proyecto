#pragma once
// =============================================================================
//  MÓDULO 2 (José) - CircularBuffer.h
//  Problema clásico Productor-Consumidor con buffer circular de tamaño finito.
//  Usa explícitamente:
//   - std::mutex + std::unique_lock para exclusión mutua del buffer
//   - std::counting_semaphore (<semaphore> C++20) para espacios libres y ocupados
//   - std::condition_variable para cierre limpio (stop) sin espera activa
// =============================================================================
#include <condition_variable>
#include <mutex>
#include <optional>
#include <semaphore>
#include <vector>

template <typename T>
class CircularBuffer {
public:
    explicit CircularBuffer(int capacity)
        : cap_(capacity > 0 ? capacity : 1),
          buf_(cap_),
          freeSlots_(cap_),
          filledSlots_(0) {}

    // Productor: espera si el buffer está lleno (semáforo + CV)
    bool push(T item) {
        std::unique_lock<std::mutex> lk(m_);
        notFull_.wait(lk, [&] { return count_ < cap_ || stopped_; });
        if (stopped_) return false;

        // Adquirir permiso del semáforo de espacios libres (siempre > 0 aquí)
        freeSlots_.acquire();
        try {
            buf_[tail_] = std::move(item);
        } catch (...) {
            freeSlots_.release();  // restaurar invariante si la asignación falla
            throw;
        }
        tail_ = (tail_ + 1) % cap_;
        count_++;
        totalProduced_++;
        filledSlots_.release();
        notEmpty_.notify_one();
        return true;
    }

    // Consumidor: intenta extraer sin bloquear indefinidamente si stopped_
    std::optional<T> pop() {
        std::unique_lock<std::mutex> lk(m_);
        notEmpty_.wait(lk, [&] { return count_ > 0 || stopped_; });
        if (count_ == 0 && stopped_) return std::nullopt;

        filledSlots_.acquire();
        std::optional<T> item;
        try {
            item.emplace(std::move(buf_[head_]));
        } catch (...) {
            filledSlots_.release();  // restaurar invariante si el move-constructor falla
            throw;
        }
        head_ = (head_ + 1) % cap_;
        count_--;
        totalConsumed_++;
        freeSlots_.release();
        notFull_.notify_one();
        return *item;
    }

    // Extracción no bloqueante (para el despachador por ticks)
    std::optional<T> tryPop() {
        std::lock_guard<std::mutex> lk(m_);
        if (count_ == 0) return std::nullopt;
        filledSlots_.acquire();
        std::optional<T> item;
        try {
            item.emplace(std::move(buf_[head_]));
        } catch (...) {
            filledSlots_.release();  // restaurar invariante si el move-constructor falla
            throw;
        }
        head_ = (head_ + 1) % cap_;
        count_--;
        totalConsumed_++;
        freeSlots_.release();
        notFull_.notify_one();
        return *item;
    }

    void stop() {
        {
            std::lock_guard<std::mutex> lk(m_);
            stopped_ = true;
        }
        notEmpty_.notify_all();
        notFull_.notify_all();
    }

    int size() const {
        std::lock_guard<std::mutex> lk(m_);
        return count_;
    }
    int capacity() const { return cap_; }
    int totalProduced() const {
        std::lock_guard<std::mutex> lk(m_);
        return totalProduced_;
    }
    int totalConsumed() const {
        std::lock_guard<std::mutex> lk(m_);
        return totalConsumed_;
    }

private:
    int cap_;
    std::vector<T> buf_;
    int head_ = 0;
    int tail_ = 0;
    int count_ = 0;
    int totalProduced_ = 0;
    int totalConsumed_ = 0;
    bool stopped_ = false;

    mutable std::mutex m_;
    std::condition_variable notEmpty_;
    std::condition_variable notFull_;
    std::counting_semaphore<> freeSlots_;
    std::counting_semaphore<> filledSlots_;
};
