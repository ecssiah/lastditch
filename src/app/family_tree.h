#ifndef APP_FAMILY_TREE_H
#define APP_FAMILY_TREE_H

#include "app/nation.h"

#include "core/memory.h"
#include "core/types.h"

struct Agent;

typedef enum KinRelation
{
    KIN_RELATION_NONE,
    KIN_RELATION_SELF,
    KIN_RELATION_PARTNER,
    KIN_RELATION_PARENT,
    KIN_RELATION_CHILD,
    KIN_RELATION_SIBLING,
    KIN_RELATION_GRANDPARENT,
    KIN_RELATION_GRANDCHILD,
    KIN_RELATION_PARENTS_SIBLING,
    KIN_RELATION_SIBLINGS_CHILD,
    KIN_RELATION_COUSIN,
    KIN_RELATION_COUNT
} KinRelation;

typedef struct FamilyMember
{
    s32 id;
    s32 mother_id;
    s32 father_id;
    s32 partner_id;
    u16 name;
    u16 surname;
    u8 gender;
} FamilyMember;

typedef struct FamilyTree
{
    FamilyMember *member;
    s32 count;
    s32 capacity;
} FamilyTree;

extern const char *const KIN_RELATION_NAME[KIN_RELATION_COUNT][GENDER_COUNT];

void family_tree_init(FamilyTree *tree,
                       MemoryArena *arena,
                       s32 capacity);

void family_tree_add(FamilyTree *tree,
                 const struct Agent *agent,
                     u16 surname);

FamilyMember *family_tree_find(const FamilyTree *tree,
                     s32 id);

void family_tree_set_parents(FamilyTree *tree,
                         s32 id,
                         s32 mother_id,
                         s32 father_id);

void family_tree_pair(FamilyTree *tree,
                  s32 a_id,
                  s32 b_id);

int family_tree_is_child_of(const FamilyTree *tree,
                            s32 child_id,
                            s32 parent_id);

s32 family_tree_find_relatives(const FamilyTree *tree,
                               s32 id,
                               KinRelation relation,
                               s32 *relative_ids,
                               s32 capacity);

KinRelation family_tree_get_relation(const FamilyTree *tree,
                                 s32 id,
                                 s32 other_id);

#endif
