#include "test.h"

#include <stdint.h>
#include <string.h>

#include "core/color.h"
#include "core/geometry.h"
#include "core/random.h"
#include "core/snapshot.h"

static void
test_core_arena(void)
{
    MemoryArena arena;
    memset(&arena, 0, sizeof(arena));

    const u64 block_count = memory_get_block_count();

    memory_arena_init(&arena, "test", 4096);

    TEST_CHECK(memory_get_block_count() == block_count + 1);
    TEST_CHECK(arena.base != NULL);
    TEST_CHECK(arena.capacity == 4096);

    u8 *first = (u8 *)memory_arena_push(&arena, sizeof(u8), 3);
    s32 *second = (s32 *)memory_arena_push(&arena, sizeof(s32), 5);
    u8 *empty = (u8 *)memory_arena_push(&arena, sizeof(u8), 0);

    TEST_CHECK((uintptr_t)first % MEMORY_ALIGNMENT == 0);
    TEST_CHECK((uintptr_t)second % MEMORY_ALIGNMENT == 0);
    TEST_CHECK((u8 *)second >= first + 3);
    TEST_CHECK(empty != NULL && empty >= (u8 *)(second + 5));
    TEST_CHECK_S32(second[4], 0);
    TEST_CHECK(arena.used <= arena.capacity);

    TEST_CHECK(memory_get_block_count() == block_count + 1);

    memory_require_room("test", 5, 5);

    memory_arena_quit(&arena);

    TEST_CHECK(arena.base == NULL);
    TEST_CHECK(arena.used == 0);
}

static void
test_core_random(void)
{
    static Random random;
    static Random other;
    u32 value = 0;

    random_seed(&random, 5489u);

    TEST_CHECK(random_next_u32(&random) == 3499211612u);
    TEST_CHECK(random_next_u32(&random) == 581869302u);
    TEST_CHECK(random_next_u32(&random) == 3890346734u);

    for (s32 index = 3; index < 10000; ++index)
    {
        value = random_next_u32(&random);
    }

    TEST_CHECK(value == 4123659995u);

    random_seed(&random, 1388u);
    random_seed(&other, 1388u);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 1000; ++index)
    {
        TEST_CHECK(random_uniform_s32(&random, -50, 50) == random_uniform_s32(&other, -50, 50));
    }
    TEST_TALLY_END();

    random_seed(&other, 1389u);

    TEST_CHECK(random_next_u32(&random) != random_next_u32(&other));

    s32 histogram[12];
    memset(histogram, 0, sizeof(histogram));
    random_seed(&random, 7u);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 12000; ++index)
    {
        const s32 draw = random_uniform_s32(&random, 3, 14);

        TEST_CHECK(draw >= 3 && draw <= 14);

        if (draw >= 3 && draw <= 14)
        {
            histogram[draw - 3]++;
        }
    }
    TEST_TALLY_END();

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 12; ++index)
    {
        TEST_CHECK(histogram[index] > 800 && histogram[index] < 1200);
    }
    TEST_TALLY_END();

    random_seed(&random, 99u);
    random_seed(&other, 99u);

    TEST_CHECK_S32(random_uniform_s32(&random, 5, 5), 5);
    TEST_CHECK(random_next_u32(&random) == random_next_u32(&other));

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < 2000; ++index)
    {
        const f32 draw = random_uniform_f32(&random, -120.0f, 120.0f);

        TEST_CHECK(draw >= -120.0f && draw <= 120.0f);
    }
    TEST_TALLY_END();
}

static void
test_core_scalar(void)
{
    const SinCos quarter = f32_sin_cos(F32_PI / 2.0f);

    TEST_CHECK_F32(f32_to_radians(180.0f), F32_PI, 1e-6f);
    TEST_CHECK_F32(f32_to_degrees(F32_PI), 180.0f, 1e-4f);
    TEST_CHECK_F32(f32_square_root(2.25f), 1.5f, 0.0f);
    TEST_CHECK_F32(quarter.sin, 1.0f, 1e-6f);
    TEST_CHECK_F32(quarter.cos, 0.0f, 1e-6f);
    TEST_CHECK_F32(f32_floor(-0.5f), -1.0f, 0.0f);
    TEST_CHECK_F32(f32_ceil(2.1f), 3.0f, 0.0f);
    TEST_CHECK_F32(f32_abs(-3.5f), 3.5f, 0.0f);
    TEST_CHECK_F32(f32_min(1.0f, 2.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(f32_max(1.0f, 2.0f), 2.0f, 0.0f);
    TEST_CHECK_F32(f32_clamp(5.0f, 0.0f, 1.0f), 1.0f, 0.0f);
    TEST_CHECK_F32(f32_clamp(-5.0f, 0.0f, 1.0f), 0.0f, 0.0f);
    TEST_CHECK_F32(f32_clamp(0.25f, 0.0f, 1.0f), 0.25f, 0.0f);
    TEST_CHECK(f32_infinity() > 3.0e38f);
    TEST_CHECK(-f32_infinity() < -3.0e38f);
    TEST_CHECK_S32(s32_min(-3, 4), -3);
    TEST_CHECK_S32(s32_max(-3, 4), 4);

    TEST_CHECK_F32(angle_get_shortest_delta(350.0f, 10.0f), 20.0f, 0.0f);
    TEST_CHECK_F32(angle_get_shortest_delta(10.0f, 350.0f), -20.0f, 0.0f);
    TEST_CHECK_F32(angle_get_shortest_delta(0.0f, 180.0f), 180.0f, 0.0f);

    TEST_CHECK(angle_interpolate_to(0.0f, 90.0f, 5.0f, 0.1f) > 0.0f);
    TEST_CHECK(angle_interpolate_to(0.0f, 90.0f, 5.0f, 0.1f) < 90.0f);
    TEST_CHECK_F32(angle_interpolate_to(90.0f, 90.0f, 5.0f, 0.1f), 90.0f, 0.0f);
}

static void
test_core_vector(void)
{
    const Vec3 a = vec3_make(1.0f, 2.0f, 3.0f);
    const Vec3 b = vec3_make(-4.0f, 5.0f, 0.5f);
    const Vec3 sum = vec3_add(a, b);
    const Vec3 cross = vec3_cross(vec3_make(1.0f, 0.0f, 0.0f), vec3_make(0.0f, 1.0f, 0.0f));
    const Vec3 unit = vec3_normalize(vec3_make(3.0f, 0.0f, 4.0f));
    const Vec3 zero = vec3_normalize(vec3_make(0.0f, 0.0f, 0.0f));
    const Quaternion yaw_90 = quaternion_from_euler_degrees(0.0f, 0.0f, 90.0f);
    const Quaternion pitch_45 = quaternion_from_euler_degrees(45.0f, 0.0f, 0.0f);
    const Quaternion half = quaternion_spherical_interpolation_to(
        quaternion_identity(),
        yaw_90,
        0.5f);
    const Quaternion yaw_45 = quaternion_from_euler_degrees(0.0f, 0.0f, 45.0f);
    const Quaternion quarter = quaternion_spherical_interpolation_to(
        quaternion_identity(),
        yaw_90,
        0.25f);
    const Quaternion yaw_22 = quaternion_from_euler_degrees(0.0f, 0.0f, 22.5f);
    const Quaternion beyond = quaternion_spherical_interpolation_to(
        quaternion_identity(),
        yaw_90,
        7.0f);
    const Quaternion general = quaternion_from_euler_degrees(30.0f, 0.0f, 60.0f);
    const Quaternion rolled = quaternion_from_euler_degrees(0.0f, 90.0f, 0.0f);
    const Quaternion product = quaternion_multiply(
        quaternion_make(1.0f, 2.0f, 3.0f, 4.0f),
        quaternion_make(5.0f, 6.0f, 7.0f, 8.0f)
    );
    const Vec3 general_forward = rotation_get_forward(vec3_make(30.0f, 0.0f, 60.0f));

    TEST_CHECK_F32(sum.x, -3.0f, 0.0f);
    TEST_CHECK_F32(sum.y, 7.0f, 0.0f);
    TEST_CHECK_F32(sum.z, 3.5f, 0.0f);
    TEST_CHECK_F32(vec3_subtract(a, b).x, 5.0f, 0.0f);
    TEST_CHECK_F32(vec3_scale(2.0f, a).z, 6.0f, 0.0f);
    TEST_CHECK_F32(vec3_dot(a, b), 7.5f, 0.0f);
    TEST_CHECK_F32(cross.z, 1.0f, 0.0f);
    TEST_CHECK_F32(vec3_length(vec3_make(3.0f, 0.0f, 4.0f)), 5.0f, 0.0f);
    TEST_CHECK_F32(unit.x, 0.6f, 1e-6f);
    TEST_CHECK_F32(unit.z, 0.8f, 1e-6f);
    TEST_CHECK_F32(zero.x + zero.y + zero.z, 0.0f, 0.0f);
    TEST_CHECK_F32(vec3_min(a, b).x, -4.0f, 0.0f);
    TEST_CHECK_F32(vec3_max(a, b).y, 5.0f, 0.0f);
    TEST_CHECK_S32(ivec2_add(ivec2_make(1, 2), ivec2_make(3, 4)).y, 6);
    TEST_CHECK_S32(ivec2_subtract(ivec2_make(1, 2), ivec2_make(3, 4)).x, -2);
    TEST_CHECK_F32(vec3_from_ivec3(ivec3_make(1, -2, 3)).y, -2.0f, 0.0f);

    Vec3 forward = quaternion_get_forward(quaternion_identity());
    Vec3 right = quaternion_get_right(quaternion_identity());
    Vec3 up = quaternion_get_up(quaternion_identity());

    TEST_CHECK_F32(forward.x, 1.0f, 0.0f);
    TEST_CHECK_F32(right.y, -1.0f, 0.0f);
    TEST_CHECK_F32(up.z, 1.0f, 0.0f);

    forward = quaternion_get_forward(yaw_90);

    TEST_CHECK_F32(forward.x, 0.0f, 1e-6f);
    TEST_CHECK_F32(forward.y, 1.0f, 1e-6f);

    forward = quaternion_get_forward(pitch_45);

    TEST_CHECK(forward.z > 0.7f && forward.x > 0.7f);

    forward = rotation_get_forward(vec3_make(0.0f, 0.0f, 90.0f));
    right = rotation_get_right(vec3_make(0.0f, 0.0f, 90.0f));

    TEST_CHECK_F32(forward.y, 1.0f, 1e-6f);
    TEST_CHECK_F32(right.x, 1.0f, 1e-6f);

    TEST_CHECK_F32(product.x, 24.0f, 0.0f);
    TEST_CHECK_F32(product.y, 48.0f, 0.0f);
    TEST_CHECK_F32(product.z, 48.0f, 0.0f);
    TEST_CHECK_F32(product.w, -6.0f, 0.0f);

    forward = quaternion_get_forward(general);
    right = quaternion_get_right(general);

    TEST_CHECK_F32(forward.x, general_forward.x, 1e-6f);
    TEST_CHECK_F32(forward.y, general_forward.y, 1e-6f);
    TEST_CHECK_F32(forward.z, general_forward.z, 1e-6f);
    TEST_CHECK_F32(forward.z, 0.5f, 1e-6f);
    TEST_CHECK_F32(right.z, 0.0f, 1e-6f);
    TEST_CHECK_F32(vec3_dot(forward, right), 0.0f, 1e-6f);
    TEST_CHECK_F32(
        vec3_length(quaternion_rotate_vector(general, vec3_make(1.0f, 2.0f, 3.0f))),
        f32_square_root(14.0f),
        1e-5f);

    forward = quaternion_get_forward(rolled);
    up = quaternion_get_up(rolled);

    TEST_CHECK_F32(forward.x, 1.0f, 1e-6f);
    TEST_CHECK_F32(up.z, 0.0f, 1e-6f);
    TEST_CHECK_F32(f32_abs(up.y), 1.0f, 1e-6f);

    TEST_CHECK_F32(half.z, yaw_45.z, 1e-6f);
    TEST_CHECK_F32(half.w, yaw_45.w, 1e-6f);

    TEST_CHECK_F32(quarter.z, yaw_22.z, 1e-6f);
    TEST_CHECK_F32(quarter.w, yaw_22.w, 1e-6f);
    TEST_CHECK_F32(beyond.z, yaw_90.z, 1e-6f);
    TEST_CHECK_F32(beyond.w, yaw_90.w, 1e-6f);
    TEST_CHECK_F32(quaternion_dot(yaw_90, yaw_90), 1.0f, 1e-6f);
    TEST_CHECK_F32(quaternion_normalize(quaternion_make(0.0f, 0.0f, 0.0f, 0.0f)).w, 1.0f, 0.0f);
    TEST_CHECK_F32(quaternion_negate(yaw_90).z, -yaw_90.z, 0.0f);
}

static void
test_core_matrix(void)
{
    const Mat4 identity = mat4_diagonal(1.0f);
    const Mat4 translation = mat4_translate(identity, vec3_make(1.0f, 2.0f, 3.0f));
    const Mat4 rotation = mat4_rotate(identity, F32_PI / 2.0f, vec3_make(0.0f, 0.0f, 2.0f));
    const Mat4 product = mat4_multiply(translation, rotation);
    const Mat4 same = mat4_multiply(identity, translation);
    const Mat4 view = mat4_view(vec3_make(5.0f, 6.0f, 7.0f), quaternion_identity());
    const Mat4 orthographic = mat4_orthographic(
        vec2_make(0.0f, 0.0f),
        vec2_make(800.0f, 600.0f),
        0.0f,
        1.0f);
    const Mat4 projection = mat4_projection(F32_PI / 3.0f, 1.5f, 0.1f, 1000.0f);

    TEST_CHECK(sizeof(Mat4) == 16 * sizeof(f32));

    TEST_TALLY_BEGIN();
    for (s32 column = 0; column < 4; ++column)
    {
        for (s32 row = 0; row < 4; ++row)
        {
            TEST_CHECK_F32(identity.entry[column][row], column == row ? 1.0f : 0.0f, 0.0f);
            TEST_CHECK_F32(same.entry[column][row], translation.entry[column][row], 0.0f);
        }
    }
    TEST_TALLY_END();

    TEST_CHECK_F32(translation.entry[3][0], 1.0f, 0.0f);
    TEST_CHECK_F32(translation.entry[3][1], 2.0f, 0.0f);
    TEST_CHECK_F32(translation.entry[3][2], 3.0f, 0.0f);

    TEST_CHECK_F32(rotation.entry[0][0], 0.0f, 1e-6f);
    TEST_CHECK_F32(rotation.entry[0][1], 1.0f, 1e-6f);
    TEST_CHECK_F32(rotation.entry[1][0], -1.0f, 1e-6f);
    TEST_CHECK_F32(product.entry[3][0], 1.0f, 0.0f);
    TEST_CHECK_F32(product.entry[0][1], 1.0f, 1e-6f);

    TEST_CHECK_F32(
        (
            view.entry[0][0] * 5.0f +
            view.entry[1][0] * 6.0f +
            view.entry[2][0] * 7.0f +
            view.entry[3][0]
        ),
        0.0f,
        1e-5f
    );
    TEST_CHECK_F32(
        (
            view.entry[0][2] * 5.0f +
            view.entry[1][2] * 6.0f +
            view.entry[2][2] * 7.0f +
            view.entry[3][2]
        ),
        0.0f,
        1e-5f
    );

    TEST_CHECK_F32(orthographic.entry[3][0], -1.0f, 0.0f);
    TEST_CHECK_F32(orthographic.entry[3][1], 1.0f, 0.0f);
    TEST_CHECK_F32(orthographic.entry[0][0] * 800.0f + orthographic.entry[3][0], 1.0f, 1e-6f);
    TEST_CHECK_F32(orthographic.entry[1][1] * 600.0f + orthographic.entry[3][1], -1.0f, 1e-6f);

    TEST_CHECK_F32(projection.entry[2][3], -1.0f, 0.0f);
    TEST_CHECK_F32(projection.entry[1][1] / projection.entry[0][0], 1.5f, 1e-5f);
}

static void
test_core_bounds(void)
{
    const IBounds2 outer = ibounds2_make(0, 0, 10, 10);
    const IBounds2 inner = ibounds2_make(3, 4, 6, 8);
    const IBounds2 corner = ibounds2_make(8, 8, 20, 20);
    const IBounds2 touching = ibounds2_make(10, 0, 20, 10);
    const IBounds2 cover = ibounds2_make(-1, -1, 11, 11);

    TEST_CHECK(ibounds2_overlaps(outer, inner));
    TEST_CHECK(ibounds2_overlaps(outer, corner));
    TEST_CHECK(!ibounds2_overlaps(outer, touching));
    TEST_CHECK_S32(ibounds2_size(inner).x, 3);
    TEST_CHECK_S32(ibounds2_size(inner).y, 4);
    TEST_CHECK_S32(ibounds2_intersection(outer, corner).min.x, 8);
    TEST_CHECK_S32(ibounds2_intersection(outer, corner).max.y, 10);

    IBounds2List list = ibounds2_subtract(outer, inner);
    s32 area = 0;

    TEST_CHECK_S32(list.count, 4);

    TEST_TALLY_BEGIN();
    for (s32 index = 0; index < list.count; ++index)
    {
        const IVec2 size = ibounds2_size(list.values[index]);

        TEST_CHECK(size.x > 0 && size.y > 0);
        TEST_CHECK(!ibounds2_overlaps(list.values[index], inner));

        for (s32 other = index + 1; other < list.count; ++other)
        {
            TEST_CHECK(!ibounds2_overlaps(list.values[index], list.values[other]));
        }

        area += size.x * size.y;
    }
    TEST_TALLY_END();

    TEST_CHECK_S32(area, 10 * 10 - 3 * 4);

    list = ibounds2_subtract(outer, corner);

    TEST_CHECK_S32(list.count, 2);

    list = ibounds2_subtract(outer, touching);

    TEST_CHECK_S32(list.count, 1);
    TEST_CHECK_S32(list.values[0].max.x, 10);

    list = ibounds2_subtract(outer, cover);

    TEST_CHECK_S32(list.count, 0);
}

static void
test_core_ray(void)
{
    const Vec3 center = vec3_make(5.0f, 0.0f, 0.0f);
    const Vec3 radius = vec3_make(1.0f, 0.5f, 2.0f);

    TEST_CHECK_F32(
        ray_hit_box(vec3_make(0.0f, 0.0f, 0.0f), vec3_make(1.0f, 0.0f, 0.0f), center, radius),
        4.0f,
        1e-5f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(10.0f, 0.0f, 0.0f), vec3_make(-1.0f, 0.0f, 0.0f), center, radius),
        4.0f,
        1e-5f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(5.0f, 0.2f, 1.0f), vec3_make(0.0f, 0.0f, 1.0f), center, radius),
        0.0f,
        0.0f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(0.0f, 0.4f, 0.0f), vec3_make(1.0f, 0.0f, 0.0f), center, radius),
        4.0f,
        1e-5f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(0.0f, 0.6f, 0.0f), vec3_make(1.0f, 0.0f, 0.0f), center, radius),
        RAY_MISS,
        0.0f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(0.0f, 0.0f, 0.0f), vec3_make(-1.0f, 0.0f, 0.0f), center, radius),
        RAY_MISS,
        0.0f);
    TEST_CHECK_F32(
        ray_hit_box(vec3_make(0.0f, 0.0f, 0.0f), vec3_make(0.0f, 1.0f, 0.0f), center, radius),
        RAY_MISS,
        0.0f);

    {
        const Vec3 diagonal = vec3_normalize(vec3_make(1.0f, 1.0f, 0.0f));
        const f32 distance = ray_hit_box(vec3_make(0.0f, -4.0f, 0.0f), diagonal, center, radius);

        TEST_CHECK_F32(distance, 4.0f * f32_square_root(2.0f), 1e-4f);
    }

    TEST_CHECK_F32(
        ray_hit_box(
            vec3_make(0.0f, -4.0f, 0.0f),
            vec3_normalize(vec3_make(1.0f, 0.5f, 0.0f)),
            center,
            radius),
        RAY_MISS,
        0.0f);
}

#define TEST_CORE_SNAPSHOT_CAPACITY 4096
#define TEST_CORE_SNAPSHOT_BYTES ((size_t)1 << 20)

typedef struct TestSnapshotState
{
    MemoryArena memory;
    s32 count;
    f32 *value;
    u8 *flag;
    Random random;
} TestSnapshotState;

static void
test_core_snapshot_init(TestSnapshotState *state)
{
    memory_arena_init(&state->memory, "snapshot test", TEST_CORE_SNAPSHOT_BYTES);

    state->value = (f32 *)memory_arena_push(
        &state->memory,
        sizeof(f32),
        TEST_CORE_SNAPSHOT_CAPACITY);
    state->flag = (u8 *)memory_arena_push(
        &state->memory,
        sizeof(u8),
        TEST_CORE_SNAPSHOT_CAPACITY);
}

static void
test_core_snapshot(void)
{
    static TestSnapshotState saved;
    static TestSnapshotState loaded;

    memset(&saved, 0, sizeof(saved));
    memset(&loaded, 0, sizeof(loaded));

    test_core_snapshot_init(&saved);
    random_seed(&saved.random, 11u);

    saved.count = 100;

    for (s32 i = 0; i < saved.count; ++i)
    {
        saved.value[i] = (f32)i * 0.5f;
        saved.flag[i] = (u8)(i % 3 == 0);
    }

    random_uniform_s32(&saved.random, 0, 100);

    SDL_IOStream *stream = SDL_IOFromDynamicMem();

    TEST_CHECK(snapshot_write(stream, &saved, sizeof(saved), &saved.memory));

    const Sint64 size = SDL_TellIO(stream);

    TEST_CHECK(size > 0 && (size_t)size < sizeof(saved) + saved.memory.used / 4);

    test_core_snapshot_init(&loaded);
    TEST_CHECK(loaded.memory.base != saved.memory.base);

    SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET);
    TEST_CHECK(snapshot_read(stream, &loaded, sizeof(loaded), &loaded.memory));

    TEST_CHECK(
        (u8 *)loaded.value >= loaded.memory.base &&
        (u8 *)loaded.value < loaded.memory.base + loaded.memory.capacity);
    TEST_CHECK(
        (u8 *)loaded.flag >= loaded.memory.base &&
        (u8 *)loaded.flag < loaded.memory.base + loaded.memory.capacity);
    TEST_CHECK(loaded.memory.name != NULL && strcmp(loaded.memory.name, "snapshot test") == 0);
    TEST_CHECK_S32(loaded.count, saved.count);
    TEST_CHECK(memcmp(loaded.value, saved.value, sizeof(f32) * TEST_CORE_SNAPSHOT_CAPACITY) == 0);
    TEST_CHECK(memcmp(loaded.flag, saved.flag, TEST_CORE_SNAPSHOT_CAPACITY) == 0);

    TEST_CHECK_S32(
        random_uniform_s32(&loaded.random, 0, 1000000),
        random_uniform_s32(&saved.random, 0, 1000000));

    SDL_SeekIO(stream, 0, SDL_IO_SEEK_SET);
    TEST_CHECK(!snapshot_read(stream, &loaded, sizeof(loaded) - sizeof(Random), &loaded.memory));

    SDL_CloseIO(stream);
    memory_arena_quit(&saved.memory);
    memory_arena_quit(&loaded.memory);
}

void
test_core_run(void)
{
    TEST_CHECK_F32(COLOR_CYAN.g + COLOR_CYAN.b + COLOR_CYAN.a - COLOR_CYAN.r, 3.0f, 0.0f);
    TEST_CHECK_F32(color_make(0.1f, 0.2f, 0.3f, 0.4f).b, 0.3f, 0.0f);

    test_core_arena();
    test_core_random();
    test_core_scalar();
    test_core_vector();
    test_core_matrix();
    test_core_bounds();
    test_core_ray();
    test_core_snapshot();
}
