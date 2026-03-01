#ifndef ECS_REGISTRY_HPP
#define ECS_REGISTRY_HPP

#include "ecs/Entity.hpp"
#include "ecs/Component.hpp"
#include "ecs/ComponentStore.hpp"
#include <QUuid>
#include <vector>
#include <unordered_map>
#include <memory>
#include <functional>

namespace std
{
    template<>
    struct hash<QUuid>
    {
        size_t operator()(const QUuid& uuid) const noexcept
        {
            return qHash(uuid);
        }
    };
}

namespace ecs
{

class Registry
{
public:

    // --- Entity lifecycle ---

    Entity Create()
    {
        // Reserve index 0 so no real entity compares equal to NullEntity
        if (generations.empty())
            generations.push_back(0);

        Entity e;

        if (!freeList.empty())
        {
            uint32_t idx = freeList.back();
            freeList.pop_back();
            uint8_t gen = generations[idx];
            e = MakeEntity(idx, gen);
        }
        else
        {
            uint32_t idx = static_cast<uint32_t>(generations.size());
            generations.push_back(0);
            e = MakeEntity(idx, 0);
        }

        alive.push_back(e);

        return e;
    }

    Entity Create(const QUuid& uuid)
    {
        Entity e = Create();
        entityToUuid[e] = uuid;
        uuidToEntity[uuid] = e;
        return e;
    }

    void Destroy(Entity e)
    {
        if (!IsAlive(e))
            return;

        // Remove from all component stores
        for (auto& [typeId, store] : stores)
            store->Remove(e);

        // Remove UUID mapping
        auto uuidIt = entityToUuid.find(e);
        if (uuidIt != entityToUuid.end())
        {
            uuidToEntity.erase(uuidIt->second);
            entityToUuid.erase(uuidIt);
        }

        // Remove from alive list
        for (auto it = alive.begin(); it != alive.end(); ++it)
        {
            if (*it == e)
            {
                alive.erase(it);
                break;
            }
        }

        // Bump generation for reuse
        uint32_t idx = EntityIndex(e);
        generations[idx]++;
        freeList.push_back(idx);
    }

    bool IsAlive(Entity e) const
    {
        uint32_t idx = EntityIndex(e);
        if (idx >= generations.size())
            return false;
        return EntityGeneration(e) == generations[idx];
    }

    const std::vector<Entity>& Alive() const { return alive; }

    // --- QUuid mapping ---

    Entity FindByUuid(const QUuid& uuid) const
    {
        auto it = uuidToEntity.find(uuid);
        return (it != uuidToEntity.end()) ? it->second : NullEntity;
    }

    QUuid GetUuid(Entity e) const
    {
        auto it = entityToUuid.find(e);
        return (it != entityToUuid.end()) ? it->second : QUuid();
    }

    // --- Component CRUD ---

    template<typename T, typename... Args>
    T& Emplace(Entity e, Args&&... args)
    {
        return GetOrCreateStore<T>().Emplace(e, std::forward<Args>(args)...);
    }

    template<typename T>
    T& Add(Entity e, const T& component)
    {
        return GetOrCreateStore<T>().Add(e, component);
    }

    template<typename T>
    T& Get(Entity e)
    {
        return GetOrCreateStore<T>().Get(e);
    }

    template<typename T>
    const T& Get(Entity e) const
    {
        return GetStore<T>()->Get(e);
    }

    template<typename T>
    void Remove(Entity e)
    {
        auto* store = GetStore<T>();
        if (store)
            store->Remove(e);
    }

    template<typename T>
    bool Has(Entity e) const
    {
        auto* store = GetStore<T>();
        return store ? store->Has(e) : false;
    }

    // --- Views ---

    template<typename T>
    void Each(std::function<void(Entity, T&)> fn)
    {
        GetOrCreateStore<T>().Each(fn);
    }

    template<typename T>
    void Each(std::function<void(Entity, const T&)> fn) const
    {
        auto* store = GetStore<T>();
        if (store)
            store->Each(fn);
    }

    template<typename T1, typename T2>
    void View(std::function<void(Entity, T1&, T2&)> fn)
    {
        auto& s1 = GetOrCreateStore<T1>();
        auto& s2 = GetOrCreateStore<T2>();

        // Iterate over the smaller store
        if (s1.Size() <= s2.Size())
        {
            for (Entity e : s1.Entities())
            {
                if (s2.Has(e))
                    fn(e, s1.Get(e), s2.Get(e));
            }
        }
        else
        {
            for (Entity e : s2.Entities())
            {
                if (s1.Has(e))
                    fn(e, s1.Get(e), s2.Get(e));
            }
        }
    }

    template<typename T1, typename T2, typename T3>
    void View(std::function<void(Entity, T1&, T2&, T3&)> fn)
    {
        auto& s1 = GetOrCreateStore<T1>();
        auto& s2 = GetOrCreateStore<T2>();
        auto& s3 = GetOrCreateStore<T3>();

        for (Entity e : s1.Entities())
        {
            if (s2.Has(e) && s3.Has(e))
                fn(e, s1.Get(e), s2.Get(e), s3.Get(e));
        }
    }

    // --- Store access ---

    template<typename T>
    ComponentStore<T>& GetOrCreateStore()
    {
        ComponentTypeId id = GetComponentTypeId<T>();
        auto it = stores.find(id);

        if (it == stores.end())
        {
            auto store = std::make_unique<ComponentStore<T>>();
            auto* ptr = store.get();
            stores[id] = std::move(store);
            return *ptr;
        }

        return static_cast<ComponentStore<T>&>(*it->second);
    }

    template<typename T>
    ComponentStore<T>* GetStore() const
    {
        ComponentTypeId id = GetComponentTypeId<T>();
        auto it = stores.find(id);

        if (it == stores.end())
            return nullptr;

        return static_cast<ComponentStore<T>*>(it->second.get());
    }

    // --- Reset ---

    void Clear()
    {
        stores.clear();
        entityToUuid.clear();
        uuidToEntity.clear();
        alive.clear();
        generations.clear();
        freeList.clear();
    }

private:

    std::unordered_map<ComponentTypeId, std::unique_ptr<IComponentStore>> stores;
    std::unordered_map<Entity, QUuid> entityToUuid;
    std::unordered_map<QUuid, Entity> uuidToEntity;
    std::vector<Entity> alive;
    std::vector<uint8_t> generations;
    std::vector<uint32_t> freeList;
};

} // namespace ecs

#endif
