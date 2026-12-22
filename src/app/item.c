#include "app/item.h"

#include <SDL3/SDL_stdinc.h>
#include <assert.h>
#include <string.h>

#include "app/agent.h"

#include "core/log.h"

const char *const ITEM_TYPE_NAME[ITEM_TYPE_COUNT] =
{
    "ration", "water", "fuel", "metal_block", "military_cap", "merchant_cap", "head_wrap", "firearm",
    "shield", "judge_crown"
};
const char *const ITEM_DISPLAY_NAME[ITEM_TYPE_COUNT] =
{
    "Ration", "Water", "Fuel", "Metal Blocks", "Warrior's Cap", "Merchant's Cap", "Head Wrap",
    "Firearm", "Personal Shield", "Judge's Crown"
};
const char *const ITEM_DESCRIPTION[ITEM_TYPE_COUNT] =
{
    "A meal sealed in a glass package.",
    "A bottle of clean drinking water.",
    "A compact energy cell.",
    "A stack of metal blocks, made from server components, for building with.",
    "A flat-topped cap with a short peak, worn by those who serve as soldiers.",
    "A soft cap with a fur band, worn by those who deal for their nation.",
    "A length of linen wound about the head, worn by those who keep the faith.",
    "A short rifle that fires charged projectiles.",
    (
        "A belt and emitter that throws a field about its wearer, "
        "which weakens with every hit it takes."
    ),
    "A golden band about the brow that marks its wearer as the judge of a nation."
};
const ItemCategory ITEM_CATEGORY[ITEM_TYPE_COUNT] =
{
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_USABLE,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT,
    ITEM_CATEGORY_EQUIPMENT
};
const EquipmentSlot ITEM_EQUIPMENT_SLOT[ITEM_TYPE_COUNT] =
{
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_NONE,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HEAD,
    EQUIPMENT_SLOT_HAND,
    EQUIPMENT_SLOT_WAIST,
    EQUIPMENT_SLOT_HEAD
};
const char *const ITEM_TEXTURE_NAME[ITEM_TEXTURE_LAYER_COUNT] =
{
    "ration",
    "water",
    "fuel",
    "metal_block",
    "military_cap",
    "merchant_cap",
    "head_wrap",
    "firearm",
    "shield",
#define NATION(id, name, texture, direction) "judge_crown_" #name,
#include "nation_types.def"
#undef NATION
};
const f32 EQUIPMENT_SLOT_HEIGHT[EQUIPMENT_SLOT_COUNT] = { 0.578125f, -0.34375f, -0.25f };
const char *const EQUIPMENT_SLOT_NAME[EQUIPMENT_SLOT_COUNT] = { "Head", "Hand", "Waist" };

Item
item_make(const ItemType type,
          const f32 amount,
          const f32 quality)
{
    Item item;

    memset(&item, 0, sizeof(item));

    item.type = type;
    item.name = ITEM_DISPLAY_NAME[type];
    item.description = ITEM_DESCRIPTION[type];
    item.amount = f32_clamp(amount, 0.0f, 1.0f);
    item.quality = f32_clamp(quality, 0.0f, 1.0f);
    item.quantity = 1;

    return item;
}

Item
item_make_judge_crown(const NationType nation_type)
{
    Item item = item_make(ITEM_TYPE_JUDGE_CROWN, 1.0f, 1.0f);

    item.nation_type = nation_type;

    return item;
}

s32
item_get_texture_layer(const Item *item)
{
    return item->type == ITEM_TYPE_JUDGE_CROWN
        ? (s32)ITEM_TYPE_JUDGE_CROWN + (s32)item->nation_type
        : (s32)item->type;
}

void
world_item_list_init(WorldItemList *list,
                     MemoryArena *arena,
                     const s32 capacity)
{
    memset(list, 0, sizeof(*list));

    list->entry = (WorldItem *)memory_arena_push(arena, sizeof(WorldItem), capacity);
    list->capacity = capacity;
}

WorldItem *
world_item_list_add(WorldItemList *list,
                    const Item item,
                    const Vec3 position)
{
    memory_require_room("item", list->count + 1, list->capacity);

    WorldItem *entry = &list->entry[list->count];

    entry->item_id = list->next_id;
    entry->item = item;
    entry->position = position;

    list->next_id += 1;
    list->count += 1;

    return entry;
}

WorldItem *
world_item_list_find(const WorldItemList *list,
                     const s32 item_id)
{
    s32 low = 0;
    s32 high = list->count - 1;

    while (low <= high)
    {
        const s32 middle = low + (high - low) / 2;

        if (list->entry[middle].item_id == item_id)
        {
            return &list->entry[middle];
        }

        if (list->entry[middle].item_id < item_id)
        {
            low = middle + 1;
        }
        else
        {
            high = middle - 1;
        }
    }

    return NULL;
}

void
world_item_list_remove(WorldItemList *list,
                       WorldItem *entry)
{
    const s32 index = (s32)(entry - list->entry);

    assert(index >= 0 && index < list->count);

    memmove(
        &list->entry[index],
        &list->entry[index + 1],
        (size_t)(list->count - index - 1) * sizeof(WorldItem)
    );

    list->count -= 1;
}

int
inventory_add(Agent *agent,
              const Item item)
{
    for (s32 index = 0; index < agent->item_count; ++index)
    {
        Item *stack = &agent->item[index];

        if (
            ITEM_CATEGORY[item.type] == ITEM_CATEGORY_USABLE &&
            stack->type == item.type &&
            stack->nation_type == item.nation_type &&
            stack->amount == item.amount &&
            stack->quality == item.quality
        )
        {
            stack->quantity += item.quantity;

            return true;
        }
    }

    if (agent->item_count >= INVENTORY_CAPACITY)
    {
        return false;
    }

    agent->item[agent->item_count] = item;

    ++agent->item_count;

    return true;
}

s32
inventory_find_type(const Agent *agent,
                    const ItemType type)
{
    for (s32 index = 0; index < agent->item_count; ++index)
    {
        if (agent->item[index].type == type)
        {
            return index;
        }
    }

    return INDEX_NONE;
}

s32
inventory_count_quantity(const Agent *agent)
{
    s32 quantity = 0;

    for (s32 index = 0; index < agent->item_count; ++index)
    {
        quantity += agent->item[index].quantity;
    }

    return quantity;
}

s32
inventory_count_type(const Agent *agent,
                     const ItemType type)
{
    s32 quantity = 0;

    for (s32 index = 0; index < agent->item_count; ++index)
    {
        quantity += agent->item[index].type == type ? agent->item[index].quantity : 0;
    }

    return quantity;
}

int
inventory_take_one(Agent *agent,
                   const ItemType type)
{
    for (s32 index = 0; index < agent->item_count; ++index)
    {
        if (agent->item[index].type == type)
        {
            if (--agent->item[index].quantity <= 0)
            {
                inventory_remove(agent, index);
            }

            return true;
        }
    }

    return false;
}

void
inventory_remove(Agent *agent,
                 const s32 index)
{
    const s32 last = agent->item_count - 1;

    assert(index >= 0 && index <= last);

    memmove(&agent->item[index], &agent->item[index + 1], sizeof(Item) * (size_t)(last - index));

    agent->item_count = last;
}

int
equipment_wear(Agent *agent,
               const Item item)
{
    const s32 slot = (s32)ITEM_EQUIPMENT_SLOT[item.type];

    if (ITEM_CATEGORY[item.type] != ITEM_CATEGORY_EQUIPMENT || agent->is_worn[slot])
    {
        return false;
    }

    agent->is_worn[slot] = 1;
    agent->worn[slot] = item;

    return true;
}

void
equipment_take_off(Agent *agent,
                   const EquipmentSlot slot)
{
    agent->is_worn[(s32)slot] = 0;
}

const Item *
equipment_get_worn(const Agent *agent,
                   const EquipmentSlot slot)
{
    return agent->is_worn[(s32)slot] ? &agent->worn[(s32)slot] : NULL;
}

#define ITEM_LOG_CAPACITY 320

int
item_pick_up(WorldItemList *items,
             Agent *agent,
             WorldItem *entry)
{
    if (!inventory_add(agent, entry->item))
    {
        return false;
    }

    world_item_list_remove(items, entry);

    char text[ITEM_LOG_CAPACITY];
    item_format_inventory(agent, text, sizeof(text));

    LOG_INFO("%s", text);

    return true;
}

int
item_equip(Agent *agent,
           const s32 index)
{
    const Item item = agent->item[index];

    if (!equipment_wear(agent, item))
    {
        return false;
    }

    inventory_remove(agent, index);

    LOG_INFO("Agent %i put on %s", (int)agent->id, item.name);

    return true;
}

void
item_format_inventory(const Agent *agent,
                      char *buffer,
                      const size_t capacity)
{
    size_t length = (size_t)SDL_snprintf(
        buffer, capacity, "Agent %i inventory (%i/%i)",
        (int)agent->id, (int)agent->item_count, INVENTORY_CAPACITY
    );

    for (s32 index = 0; index < agent->item_count && length < capacity; ++index)
    {
        const Item *item = &agent->item[index];

        length += (size_t)SDL_snprintf(buffer + length, capacity - length, "\n    %s", item->name);

        if (item->quantity > 1 && length < capacity)
        {
            length += (size_t)SDL_snprintf(
                buffer + length,
                capacity - length,
                " x%i",
                (int)item->quantity
            );
        }

        if (length < capacity)
        {
            length += (size_t)SDL_snprintf(
                buffer + length,
                capacity - length,
                ": amount %.2f, quality %.2f",
                (double)item->amount,
                (double)item->quality
            );
        }
    }
}
