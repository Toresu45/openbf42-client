// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <coroutine>
#include <exception>
#include <utility>

namespace bf {
// The owner graph contains mutually referencing services. Suspend its construction
// scope once, after all services have been bound. Every simulation and display
// call subsequently runs synchronously on the caller's thread. Destroying the
// frame tears down the services in reverse construction order.
class AiHostedLifetime {
public:
    struct promise_type {
        std::exception_ptr failure;
        AiHostedLifetime get_return_object(){
            return AiHostedLifetime{std::coroutine_handle<promise_type>::from_promise(*this)};
        }
        std::suspend_always initial_suspend() noexcept{return {};}
        std::suspend_always final_suspend() noexcept{return {};}
        void return_void() noexcept{}
        void unhandled_exception(){failure=std::current_exception();}
    };
private:
    std::coroutine_handle<promise_type> frame_;
    explicit AiHostedLifetime(std::coroutine_handle<promise_type> frame):frame_(frame){}
public:
    AiHostedLifetime(AiHostedLifetime&& other) noexcept:frame_(std::exchange(other.frame_,{})){}
    ~AiHostedLifetime(){if(frame_)frame_.destroy();}
    void initialize(){
        frame_.resume();
        if(frame_.promise().failure)std::rethrow_exception(frame_.promise().failure);
    }
};
}
