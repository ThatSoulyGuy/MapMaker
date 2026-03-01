#ifndef ECS_COMPONENT_HPP
#define ECS_COMPONENT_HPP

#include <cstdint>

namespace ecs
{

using ComponentTypeId = uint32_t;

namespace detail
{
    inline ComponentTypeId NextComponentTypeId()
    {
        static ComponentTypeId counter = 0;
        return counter++;
    }
}

template<typename T>
inline ComponentTypeId GetComponentTypeId()
{
    static const ComponentTypeId id = detail::NextComponentTypeId();
    return id;
}

} // namespace ecs

#endif
