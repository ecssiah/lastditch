#include "app/family_tree.h"

#include <string.h>

#include "app/agent.h"

const char *const KIN_RELATION_NAME[KIN_RELATION_COUNT][GENDER_COUNT] =
{
    { "stranger",    "stranger" },
    { "self",        "self" },
    { "husband",     "wife" },
    { "father",      "mother" },
    { "son",         "daughter" },
    { "brother",     "sister" },
    { "grandfather", "grandmother" },
    { "grandson",    "granddaughter" },
    { "uncle",       "aunt" },
    { "nephew",      "niece" },
    { "cousin",      "cousin" }
};

void
family_tree_init(FamilyTree *tree,
                  MemoryArena *arena,
                  const s32 capacity)
{
    memset(tree, 0, sizeof(*tree));

    tree->member = (FamilyMember *)memory_arena_push(arena, sizeof(FamilyMember), capacity);
    tree->capacity = capacity;
}

void
family_tree_add(FamilyTree *tree,
            const Agent *agent,
                const u16 surname)
{
    memory_require_room("family member", tree->count + 1, tree->capacity);

    FamilyMember *member = &tree->member[tree->count++];

    memset(member, 0, sizeof(*member));

    member->id = agent->id;
    member->mother_id = AGENT_ID_NONE;
    member->father_id = AGENT_ID_NONE;
    member->partner_id = AGENT_ID_NONE;
    member->name = agent->name;
    member->surname = surname;
    member->gender = agent->gender;
}

FamilyMember *
family_tree_find(const FamilyTree *tree,
             const s32 id)
{
    s32 low = 0;
    s32 high = tree->count - 1;

    while (low <= high)
    {
        const s32 middle = (low + high) / 2;

        if (tree->member[middle].id == id)
        {
            return &tree->member[middle];
        }

        if (tree->member[middle].id < id)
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
family_tree_set_parents(FamilyTree *tree,
                    const s32 id,
                    const s32 mother_id,
                    const s32 father_id)
{
    FamilyMember *member = family_tree_find(tree, id);

    if (member != NULL)
    {
        member->mother_id = mother_id;
        member->father_id = father_id;

        const FamilyMember *father = family_tree_find(tree, father_id);
        const FamilyMember *mother = family_tree_find(tree, mother_id);

        if (father != NULL)
        {
            member->surname = father->surname;
        }
        else if (mother != NULL)
        {
            member->surname = mother->surname;
        }
    }
}

void
family_tree_pair(FamilyTree *tree,
             const s32 a_id,
             const s32 b_id)
{
    FamilyMember *a = family_tree_find(tree, a_id);
    FamilyMember *b = family_tree_find(tree, b_id);

    if (a != NULL && b != NULL)
    {
        a->partner_id = b_id;
        b->partner_id = a_id;
    }
}

static int
family_tree_is_parent(const FamilyMember *child,
                  const s32 id)
{
    return (
        child != NULL &&
        id != AGENT_ID_NONE &&
        (child->mother_id == id || child->father_id == id)
    );
}

static int
family_tree_are_siblings(const FamilyMember *a,
                     const FamilyMember *b)
{
    return (
        a != NULL &&
        b != NULL &&
        a->id != b->id &&
        (
            (a->mother_id != AGENT_ID_NONE && a->mother_id == b->mother_id) ||
            (a->father_id != AGENT_ID_NONE && a->father_id == b->father_id)
        )
    );
}

static int
family_tree_is_grandparent(const FamilyTree *tree,
                       const FamilyMember *child,
                       const s32 id)
{
    return (
        child != NULL &&
        (
            family_tree_is_parent(family_tree_find(tree, child->mother_id), id) ||
            family_tree_is_parent(family_tree_find(tree, child->father_id), id)
        )
    );
}

static int
family_tree_is_parents_sibling(const FamilyTree *tree,
                           const FamilyMember *child,
                           const FamilyMember *other)
{
    return (
        child != NULL &&
        (
            family_tree_are_siblings(family_tree_find(tree, child->mother_id), other) ||
            family_tree_are_siblings(family_tree_find(tree, child->father_id), other)
        )
    );
}

static int
family_tree_are_cousins(const FamilyTree *tree,
                    const FamilyMember *a,
                    const FamilyMember *b)
{
    if (a == NULL || b == NULL)
    {
        return false;
    }

    const FamilyMember *a_mother = family_tree_find(tree, a->mother_id);
    const FamilyMember *a_father = family_tree_find(tree, a->father_id);
    const FamilyMember *b_mother = family_tree_find(tree, b->mother_id);
    const FamilyMember *b_father = family_tree_find(tree, b->father_id);

    return (
        family_tree_are_siblings(a_mother, b_mother) ||
        family_tree_are_siblings(a_mother, b_father) ||
        family_tree_are_siblings(a_father, b_mother) ||
        family_tree_are_siblings(a_father, b_father)
    );
}

int
family_tree_is_child_of(const FamilyTree *tree,
                        const s32 child_id,
                        const s32 parent_id)
{
    return family_tree_is_parent(family_tree_find(tree, child_id), parent_id);
}

KinRelation
family_tree_get_relation(const FamilyTree *tree,
                     const s32 id,
                     const s32 other_id)
{
    const FamilyMember *member = family_tree_find(tree, id);
    const FamilyMember *other = family_tree_find(tree, other_id);

    if (member == NULL || other == NULL)
    {
        return KIN_RELATION_NONE;
    }

    if (id == other_id)
    {
        return KIN_RELATION_SELF;
    }

    if (member->partner_id == other_id)
    {
        return KIN_RELATION_PARTNER;
    }

    if (family_tree_is_parent(member, other_id))
    {
        return KIN_RELATION_PARENT;
    }

    if (family_tree_is_parent(other, id))
    {
        return KIN_RELATION_CHILD;
    }

    if (family_tree_are_siblings(member, other))
    {
        return KIN_RELATION_SIBLING;
    }

    if (family_tree_is_grandparent(tree, member, other_id))
    {
        return KIN_RELATION_GRANDPARENT;
    }

    if (family_tree_is_grandparent(tree, other, id))
    {
        return KIN_RELATION_GRANDCHILD;
    }

    if (family_tree_is_parents_sibling(tree, member, other))
    {
        return KIN_RELATION_PARENTS_SIBLING;
    }

    if (family_tree_is_parents_sibling(tree, other, member))
    {
        return KIN_RELATION_SIBLINGS_CHILD;
    }

    return family_tree_are_cousins(tree, member, other) ? KIN_RELATION_COUSIN : KIN_RELATION_NONE;
}

s32
family_tree_find_relatives(const FamilyTree *tree,
                           const s32 id,
                           const KinRelation relation,
                           s32 *relative_ids,
                           const s32 capacity)
{
    s32 count = 0;

    for (s32 index = 0; index < tree->count && count < capacity; ++index)
    {
        const s32 other_id = tree->member[index].id;

        if (family_tree_get_relation(tree, id, other_id) == relation)
        {
            relative_ids[count++] = other_id;
        }
    }

    return count;
}
