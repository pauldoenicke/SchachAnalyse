// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <thread>

// Runs the work in a thread of its own and reports whether it ends within some seconds. If not, the thread goes on
// until the test program ends, so the work must own everything that it uses.
inline bool endsInTime(std::function<void()> work, std::chrono::seconds limit = std::chrono::seconds(10))
{
    const auto done = std::make_shared<std::promise<void>>();
    std::thread([done, work = std::move(work)] {
        work();
        done->set_value();
    }).detach();
    return done->get_future().wait_for(limit) == std::future_status::ready;
}
