#include <mutex>
#include <condition_variable>

template <typename T, int max_size>
class BlockQueue
{
public:
BlockQueue(){}
~BlockQueue(){
    clean();
}

bool push_back(T& data)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if(queue_.size() > max_size){
        return false;
    }

    queue_.push_back(data);
    return true;
}

bool pop_wait(T& data, int ms)
{
    std::lock_guard<std::mutex> lock(mutex_);

    if(queue_.empty()) {
        
        if(not_empty_.wait_for(mutex_, std::chrono::milliseconds(ms)) == std::cv_status::timeout) {
            return false;
        }

        if(queue_.empty()){
            return false;
        }
    }

    data = queue_.front();
    queue_.pop_front();
    return true;
}

bool full(){
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size() == max_size ? true : false;
}

bool empty(){
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.empty();
}

void clean()
{
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
}

private:
    mutable std::mutex mutex_;
    mutable std::condition_variable_any not_empty_;
    mutable std::list<T> queue_;
};