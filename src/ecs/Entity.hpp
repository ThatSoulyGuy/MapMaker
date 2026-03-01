#ifndef ECS_ENTITY_HPP
#define ECS_ENTITY_HPP

#include <cstdint>

namespace ecs
{

using Entity = uint32_t;

constexpr Entity NullEntity = 0;

// 24-bit index + 8-bit generation
inline constexpr uint32_t EntityIndex(Entity e)      { return e & 0x00FFFFFFu; }
inline constexpr uint8_t  EntityGeneration(Entity e)  { return static_cast<uint8_t>((e >> 24) & 0xFFu); }
inline constexpr Entity   MakeEntity(uint32_t index, uint8_t generation)
{
    return (static_cast<uint32_t>(generation) << 24) | (index & 0x00FFFFFFu);
}

} // namespace ecs

#endif
