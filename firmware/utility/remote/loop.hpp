#pragma once

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>

namespace remote {
class Loop {
   public:
	using Action = std::function<void()>;

	Loop();
	~Loop();
	Loop(const Loop&) = delete;
	Loop& operator=(const Loop&) = delete;
	Loop(Loop&&) = delete;
	Loop& operator=(Loop&&) = delete;

	void submit(Action action);
	bool wait_idle(std::chrono::milliseconds timeout);
	void request_stop();

   private:
	void run();

	std::mutex mutex_;
	std::condition_variable wake_;
	std::deque<Action> submitted_;
	bool stopping_ = false;
	std::thread thread_;
};
}
