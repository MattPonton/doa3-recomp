#ifndef DOA3_LINUX_WRL_CLIENT_H
#define DOA3_LINUX_WRL_CLIENT_H
#ifdef __cplusplus
#include <memory>
namespace Microsoft { namespace WRL {
template <typename T>
class ComPtr {
    T *ptr_ = nullptr;
public:
    ComPtr() = default;
    ComPtr(T *p) : ptr_(p) { if (ptr_) ptr_->AddRef(); }
    ComPtr(const ComPtr &o) : ptr_(o.ptr_) { if (ptr_) ptr_->AddRef(); }
    ComPtr(ComPtr &&o) noexcept : ptr_(o.ptr_) { o.ptr_ = nullptr; }
    ~ComPtr() { Reset(); }
    ComPtr &operator=(const ComPtr &o) {
        if (this != std::addressof(o)) { Reset(); ptr_ = o.ptr_; if (ptr_) ptr_->AddRef(); }
        return *this;
    }
    ComPtr &operator=(ComPtr &&o) noexcept {
        if (this != std::addressof(o)) { Reset(); ptr_ = o.ptr_; o.ptr_ = nullptr; }
        return *this;
    }
    void Reset() { if (ptr_) { ptr_->Release(); ptr_ = nullptr; } }
    T *Get() const { return ptr_; }
    T **GetAddressOf() { return &ptr_; }
    T **ReleaseAndGetAddressOf() { Reset(); return &ptr_; }
    T **operator&() { return ReleaseAndGetAddressOf(); }
    T *operator->() const { return ptr_; }
    explicit operator bool() const { return ptr_ != nullptr; }
};
}}
#endif
#endif
