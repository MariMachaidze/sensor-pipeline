#pragma once

#include <utility>

namespace robot {

// Owns one object on the heap and deletes it automatically (RAII for memory).
// Exactly one owner: copying is forbidden, moving hands ownership over.
// A template lives entirely in a header: the compiler needs the full code to build
// a version for each T you use.
template <typename T>
class UniquePtr {
public:
    UniquePtr() noexcept = default;                 // owns nothing
    explicit UniquePtr(T* p) noexcept : ptr_(p) {}  // takes ownership of p

    ~UniquePtr() { delete ptr_; }  // delete on nullptr is allowed and does nothing

    UniquePtr(const UniquePtr&) = delete;
    UniquePtr& operator=(const UniquePtr&) = delete;

    UniquePtr(UniquePtr&& other) noexcept : ptr_(std::exchange(other.ptr_, nullptr)) {}
    UniquePtr& operator=(UniquePtr&& other) noexcept {
        reset(other.release());  // take other's object, delete the one we had
        return *this;
    }

    T& operator*() const { return *ptr_; }             // *p      -> the object
    T* operator->() const noexcept { return ptr_; }    // p->x    -> the object's x
    T* get() const noexcept { return ptr_; }           // peek at the address, still owning it
    explicit operator bool() const noexcept { return ptr_ != nullptr; }  // if (p)

    // Give up ownership WITHOUT deleting. The caller must delete it now.
    T* release() noexcept { return std::exchange(ptr_, nullptr); }

    // Own p instead, and delete the object we had before.
    void reset(T* p = nullptr) noexcept {
        T* old = std::exchange(ptr_, p);  // switch to the new one first...
        delete old;                       // ...then delete the old one
    }

private:
    T* ptr_ = nullptr;  // the only data: one address. nullptr = owns nothing
};

// make_unique<Frame>(640, 480) == UniquePtr<Frame>(new Frame(640, 480)),
// without ever writing `new` yourself. The arguments are passed straight to T's constructor.
template <typename T, typename... Args>
UniquePtr<T> make_unique(Args&&... args) {
    return UniquePtr<T>(new T(std::forward<Args>(args)...));
}

}  // namespace robot
