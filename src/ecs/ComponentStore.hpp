#ifndef ECS_COMPONENTSTORE_HPP
#define ECS_COMPONENTSTORE_HPP

#include "ecs/Entity.hpp"
#include <vector>
#include <unordered_map>
#include <functional>
#include <cassert>

namespace ecs
{

class IComponentStore
{
public:
    virtual ~IComponentStore() = default;
    virtual void Remove(Entity e) = 0;
    virtual bool Has(Entity e) const = 0;
};

template<typename T>
class ComponentStore : public IComponentStore
{
public:

    template<typename... Args>
    T& Emplace(Entity e, Args&&... args)
    {
        assert(!Has(e));
        uint32_t idx = static_cast<uint32_t>(dense.size());
        dense.push_back(e);
        components.emplace_back(std::forward<Args>(args)...);
        sparse[e] = idx;
        return components.back();
    }

    T& Add(Entity e, const T& component)
    {
        return Emplace(e, component);
    }

    T& Get(Entity e)
    {
        auto it = sparse.find(e);
        assert(it != sparse.end());
        return components[it->second];
    }

    const T& Get(Entity e) const
    {
        auto it = sparse.find(e);
        assert(it != sparse.end());
        return components[it->second];
    }

    void Remove(Entity e) override
    {
        auto it = sparse.find(e);
        if (it == sparse.end())
            return;

        uint32_t idx = it->second;
        uint32_t last = static_cast<uint32_t>(dense.size()) - 1;

        if (idx != last)
        {
            dense[idx] = dense[last];
            components[idx] = std::move(components[last]);
            sparse[dense[idx]] = idx;
        }

        dense.pop_back();
        components.pop_back();
        sparse.erase(it);
    }

    bool Has(Entity e) const override
    {
        return sparse.find(e) != sparse.end();
    }

    void Each(std::function<void(Entity, T&)> fn)
    {
        for (size_t i = 0; i < dense.size(); ++i)
            fn(dense[i], components[i]);
    }

    void Each(std::function<void(Entity, const T&)> fn) const
    {
        for (size_t i = 0; i < dense.size(); ++i)
            fn(dense[i], components[i]);
    }

    const std::vector<Entity>& Entities() const { return dense; }
    std::vector<T>& Components() { return components; }
    const std::vector<T>& Components() const { return components; }
    size_t Size() const { return dense.size(); }

    void Clear()
    {
        dense.clear();
        components.clear();
        sparse.clear();
    }

private:

    std::vector<Entity> dense;
    std::vector<T> components;
    std::unordered_map<Entity, uint32_t> sparse;
};

} // namespace ecs

#endif
