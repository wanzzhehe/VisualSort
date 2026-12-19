#pragma once

#include <functional>
#include <memory>
#include <unordered_map>
#include <utility>

namespace vs {

// Base class for controller actions (buttons, dropdown selections and similar
// UI commands). Concrete handlers are registered in ActionRegistry instead of
// being dispatched through a large switch statement.
template <typename... Args>
class Action {
public:
    virtual ~Action() = default;
    virtual void Execute(Args... args) = 0;
};

// Generic callback-backed action used by registration tables.
template <typename... Args>
class CallbackAction final : public Action<Args...> {
public:
    explicit CallbackAction(std::function<void(Args...)> callback) : callback_(std::move(callback)) {}

    void Execute(Args... args) override {
        if (callback_) callback_(std::forward<Args>(args)...);
    }

private:
    std::function<void(Args...)> callback_;
};

// Registry mapping an id (e.g. ButtonId / DropdownId) to an action.
template <typename Key, typename... Args>
class ActionRegistry {
public:
    using ActionType = Action<Args...>;

    ActionRegistry() = default;
    ActionRegistry(const ActionRegistry&) = delete;
    ActionRegistry& operator=(const ActionRegistry&) = delete;

    void Register(Key key, std::unique_ptr<ActionType> action) {
        if (action) actions_[key] = std::move(action);
    }

    template <typename Fn>
    void Register(Key key, Fn&& fn) {
        std::unique_ptr<ActionType> action = std::make_unique<CallbackAction<Args...>>(
            std::function<void(Args...)>(std::forward<Fn>(fn)));
        Register(key, std::move(action));
    }

    bool Invoke(Key key, Args... args) const {
        const auto it = actions_.find(key);
        if (it == actions_.end() || !it->second) return false;
        it->second->Execute(std::forward<Args>(args)...);
        return true;
    }

    bool Contains(Key key) const { return actions_.find(key) != actions_.end(); }

private:
    std::unordered_map<Key, std::unique_ptr<ActionType>> actions_;
};

}  // namespace vs
