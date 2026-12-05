#ifndef LAB2_ARRAY_H
#define LAB2_ARRAY_H

#include <cassert>
#include <climits>
#include <cstddef>
#include <cstdlib>
#include <new>
#include <stdexcept>
#include <utility>

template <typename T>
class Array final {
    static_assert(alignof(T) <= alignof(std::max_align_t),
                  "Array storage from malloc does not support over-aligned T");

public:
    class Iterator;
    class ConstIterator;

    Array() : data_(allocate(8)), size_(0), capacity_(8) {}

    explicit Array(int capacity) : data_(nullptr), size_(0), capacity_(capacity) {
        if (capacity < 0) {
            throw std::length_error("Array capacity cannot be negative");
        }
        data_ = allocate(capacity_);
    }

    Array(const Array& other)
        : data_(allocate(other.capacity_)), size_(0), capacity_(other.capacity_) {
        try {
            for (; size_ < other.size_; ++size_) {
                construct(data_ + size_, other.data_[size_]);
            }
        } catch (...) {
            destroyRange(data_, size_);
            std::free(data_);
            throw;
        }
    }

    Array(Array&& other) noexcept
        : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
        other.data_ = nullptr;
        other.size_ = 0;
        other.capacity_ = 0;
    }

    Array& operator=(const Array& other) {
        if (this != &other) {
            Array copy(other);
            swap(copy);
        }
        return *this;
    }

    Array& operator=(Array&& other) noexcept {
        if (this != &other) {
            release();
            data_ = other.data_;
            size_ = other.size_;
            capacity_ = other.capacity_;
            other.data_ = nullptr;
            other.size_ = 0;
            other.capacity_ = 0;
        }
        return *this;
    }

    ~Array() { release(); }

    int insert(const T& value) { return insert(size_, value); }

    int insert(int index, const T& value) {
        assert(index >= 0 && index <= size_);

        T candidate(value);

        if (size_ == capacity_) {
            return growAndInsert(index, candidate);
        }

        if (index == size_) {
            relocate(data_ + size_, candidate);
            ++size_;
            return index;
        }

        const int oldSize = size_;
        relocate(data_ + oldSize, data_[oldSize - 1]);

        for (int destination = oldSize - 1; destination > index; --destination) {
            destroy(data_ + destination);
            try {
                relocate(data_ + destination, data_[destination - 1]);
            } catch (...) {
                destroyRange(data_ + destination + 1,
                             oldSize - destination);
                size_ = destination;
                throw;
            }
        }

        destroy(data_ + index);
        try {
            relocate(data_ + index, candidate);
        } catch (...) {
            destroyRange(data_ + index + 1, oldSize - index);
            size_ = index;
            throw;
        }

        size_ = oldSize + 1;
        return index;
    }

    void remove(int index) {
        assert(index >= 0 && index < size_);

        destroy(data_ + index);
        int hole = index;
        for (int source = index + 1; source < size_; ++source) {
            try {
                relocate(data_ + hole, data_[source]);
            } catch (...) {
                destroyRange(data_ + source, size_ - source);
                size_ = hole;
                throw;
            }
            destroy(data_ + source);
            hole = source;
        }
        --size_;
    }

    T& operator[](int index) {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    const T& operator[](int index) const {
        assert(index >= 0 && index < size_);
        return data_[index];
    }

    int size() const noexcept { return size_; }

    Iterator iterator() { return Iterator(this, 0, 1); }
    ConstIterator iterator() const { return ConstIterator(this, 0, 1); }

    Iterator reverseIterator() { return Iterator(this, size_ - 1, -1); }
    ConstIterator reverseIterator() const {
        return ConstIterator(this, size_ - 1, -1);
    }

    class Iterator {
        friend class Array;

        Array* owner_;
        int index_;
        int step_;

        Iterator(Array* owner, int index, int step)
            : owner_(owner), index_(index), step_(step) {}

    public:
        const T& get() const {
            assert(hasNext());
            return owner_->data_[index_];
        }

        void set(const T& value) {
            assert(hasNext());
            owner_->data_[index_] = value;
        }

        void next() { index_ += step_; }

        bool hasNext() const {
            return index_ >= 0 && index_ < owner_->size_;
        }
    };

    class ConstIterator {
        friend class Array;

        const Array* owner_;
        int index_;
        int step_;

        ConstIterator(const Array* owner, int index, int step)
            : owner_(owner), index_(index), step_(step) {}

    public:
        const T& get() const {
            assert(hasNext());
            return owner_->data_[index_];
        }

        void next() { index_ += step_; }

        bool hasNext() const {
            return index_ >= 0 && index_ < owner_->size_;
        }
    };

private:
    T* data_;
    int size_;
    int capacity_;

    void swap(Array& other) noexcept {
        using std::swap;
        swap(data_, other.data_);
        swap(size_, other.size_);
        swap(capacity_, other.capacity_);
    }

    static T* allocate(int count) {
        if (count == 0) {
            return nullptr;
        }
        if (static_cast<std::size_t>(count) >
            static_cast<std::size_t>(-1) / sizeof(T)) {
            throw std::length_error("Array allocation is too large");
        }
        void* storage = std::malloc(static_cast<std::size_t>(count) * sizeof(T));
        if (storage == nullptr) {
            throw std::bad_alloc();
        }
        return static_cast<T*>(storage);
    }

    static void construct(T* destination, const T& value) {
        ::new (static_cast<void*>(destination)) T(value);
    }

    static void relocate(T* destination, T& value) {
        ::new (static_cast<void*>(destination)) T(std::move_if_noexcept(value));
    }

    static void destroy(T* object) noexcept { object->~T(); }

    static void destroyRange(T* first, int count) noexcept {
        for (int i = count - 1; i >= 0; --i) {
            destroy(first + i);
        }
    }

    void release() noexcept {
        destroyRange(data_, size_);
        std::free(data_);
        data_ = nullptr;
        size_ = 0;
        capacity_ = 0;
    }

    int doubledCapacity() const {
        if (capacity_ == 0) {
            return 1;
        }
        if (capacity_ > INT_MAX / 2) {
            throw std::length_error("Array capacity cannot grow further");
        }
        return capacity_ * 2;
    }

    int growAndInsert(int index, T& candidate) {
        const int newCapacity = doubledCapacity();
        T* newData = allocate(newCapacity);
        int built = 0;
        try {
            for (int i = 0; i < index; ++i, ++built) {
                relocate(newData + built, data_[i]);
            }
            relocate(newData + built, candidate);
            ++built;
            for (int i = index; i < size_; ++i, ++built) {
                relocate(newData + built, data_[i]);
            }
        } catch (...) {
            destroyRange(newData, built);
            std::free(newData);
            throw;
        }

        destroyRange(data_, size_);
        std::free(data_);
        data_ = newData;
        capacity_ = newCapacity;
        size_ = built;
        return index;
    }

};

#endif
