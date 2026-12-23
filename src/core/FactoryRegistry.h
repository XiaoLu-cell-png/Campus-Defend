// =============================================================================
//  FactoryRegistry.h  ·  枚举键 → 派生类工厂（通用模板）
//  ---------------------------------------------------------------------------
//  模板参数：
//      Key  —— 注册键，通常是事件类型枚举；
//      Base —— 所有产品的抽象基类，必须有多态析构函数。
//
//  设计意图：
//      · 新增产品 = 新增一个 Base 的派生类 + 一行 registerType，不必修改分发层；
//      · static_assert 在编译期拒绝“不是 Base 派生类”的错误注册；
//      · create() 返回 unique_ptr<Base>，调用开始走虚函数派发。
// =============================================================================
#pragma once

#include <functional>
#include <map>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace cwd {

template <typename Key, typename Base>
class FactoryRegistry {
public:
    template <typename Derived>
    void registerType(Key key) {
        static_assert(std::is_base_of_v<Base, Derived>,
                      "Derived must inherit from Base");
        if (factories_.find(key) != factories_.end()) {
            throw std::logic_error("factory already registered for key");
        }
        factories_.emplace(key, [] { return std::make_unique<Derived>(); });
    }

    std::unique_ptr<Base> create(Key key) const {
        const auto it = factories_.find(key);
        if (it == factories_.end()) {
            throw std::out_of_range("factory is not registered for key");
        }
        return it->second();
    }

    bool contains(Key key) const {
        return factories_.find(key) != factories_.end();
    }

    std::size_t size() const { return factories_.size(); }

private:
    std::map<Key, std::function<std::unique_ptr<Base>()>> factories_;
};

} // namespace cwd
