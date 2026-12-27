// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// ==== Classic Look ==== (docs/MODDING.md "Classic Look") one thing of the older games' loaded off the frame thread, once. A load that
// throws logs one line and stays empty: Skate 3's is kept for that part.
#include <chrono>
#include <exception>
#include <future>
#include <iostream>
#include <memory>
#include <utility>

namespace skate3::assets {

template <class T> class ClassicLoad {
public:
    // The thing once it is there; null while it loads and after a failure. The first call starts `load`, which returns a shared_ptr<const T>.
    template <class F> std::shared_ptr<const T> get(F load) {
        if (!started_) {
            started_ = true;
            pending_ = std::async(std::launch::async, std::move(load));
        }
        if (pending_.valid() && pending_.wait_for(std::chrono::seconds(0)) == std::future_status::ready) try {
            value_ = pending_.get();
        } catch (const std::exception& e) {
            failed_ = true;
            std::cout << "CLASSIC_LOOK kept Skate 3's: " << e.what() << '\n';
        }
        return value_;
    }
    bool failed() const { return failed_; }
    // Until a load that has started is through: nothing it uses may go before it does (the game's end).
    void wait() const { if (pending_.valid()) pending_.wait(); }

private:
    std::future<std::shared_ptr<const T>> pending_;
    std::shared_ptr<const T> value_;
    bool started_ = false, failed_ = false;
};

} // namespace skate3::assets
