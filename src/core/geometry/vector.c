// ============================================================================
// File:    src/core/geometry/vector.c
// Layer:   core
// Purpose: Implementation of the vector operations declared in
//          core/geometry/vector.h.
// ============================================================================

#include "core/geometry/vector.h"
#include "core/geometry/scalar.h"

// Builds a Vec2 from its components.
Vec2
vec2_make(const f32 x,
          const f32 y)
{
    Vec2 vector;

    vector.x = x;
    vector.y = y;

    return vector;
}

// Builds a Vec3 from its components.
Vec3
vec3_make(const f32 x,
          const f32 y,
          const f32 z)
{
    Vec3 vector;

    vector.x = x;
    vector.y = y;
    vector.z = z;

    return vector;
}

// Reads the component of a vector along an axis.
f32
vec3_get(const Vec3 vector,
         const Axis axis)
{
    return axis == AXIS_X ? vector.x : (axis == AXIS_Y ? vector.y : vector.z);
}

// Sets the component of a vector along an axis.
void
vec3_set(Vec3 *vector,
         const Axis axis,
         const f32 value)
{
    if (axis == AXIS_X)
    {
        vector->x = value;
    }
    else if (axis == AXIS_Y)
    {
        vector->y = value;
    }
    else
    {
        vector->z = value;
    }
}

// Converts an integer vector to floating point.
Vec3
vec3_from_ivec3(const IVec3 vector)
{
    return vec3_make((f32)vector.x, (f32)vector.y, (f32)vector.z);
}

// Adds two vectors component by component.
Vec3
vec3_add(const Vec3 left,
         const Vec3 right)
{
    return vec3_make(left.x + right.x, left.y + right.y, left.z + right.z);
}

// Subtracts one vector from another component by component.
Vec3
vec3_subtract(const Vec3 left,
              const Vec3 right)
{
    return vec3_make(left.x - right.x, left.y - right.y, left.z - right.z);
}

// Multiplies every component of a vector by a scalar.
Vec3
vec3_scale(const f32 scalar,
           const Vec3 vector)
{
    return vec3_make(scalar * vector.x, scalar * vector.y, scalar * vector.z);
}

// Blends straight from one vector to another.
Vec3
vec3_lerp(const Vec3 from,
          const Vec3 to,
          const f32 amount)
{
    return vec3_make(
        from.x + (to.x - from.x) * amount,
        from.y + (to.y - from.y) * amount,
        from.z + (to.z - from.z) * amount
    );
}

// Takes the component-wise minimum of two vectors. Returns a vector whose components are the
// smaller of each pair.
Vec3
vec3_min(const Vec3 left,
         const Vec3 right)
{
    return vec3_make(
        left.x < right.x ? left.x : right.x,
        left.y < right.y ? left.y : right.y,
        left.z < right.z ? left.z : right.z
    );
}

// Takes the component-wise maximum of two vectors. Returns a vector whose components are the larger
// of each pair.
Vec3
vec3_max(const Vec3 left,
         const Vec3 right)
{
    return vec3_make(
        left.x > right.x ? left.x : right.x,
        left.y > right.y ? left.y : right.y,
        left.z > right.z ? left.z : right.z
    );
}

// Computes the dot product of two vectors.
f32
vec3_dot(const Vec3 left,
         const Vec3 right)
{
    return left.x * right.x + left.y * right.y + left.z * right.z;
}

// Computes the cross product of two vectors. Returns the vector left x right, perpendicular to both
// operands.
Vec3
vec3_cross(const Vec3 left,
           const Vec3 right)
{
    return vec3_make(
        left.y * right.z - left.z * right.y,
        left.z * right.x - left.x * right.z,
        left.x * right.y - left.y * right.x
    );
}

// Computes the squared length of a vector, avoiding a square root.
f32
vec3_length_squared(const Vec3 vector)
{
    return vector.x * vector.x + vector.y * vector.y + vector.z * vector.z;
}

// Computes the length of a vector.
f32
vec3_length(const Vec3 vector)
{
    return f32_square_root(vec3_length_squared(vector));
}

// Scales a vector to unit length. Returns the unit vector with the direction of vector, or the zero
// vector when vector is too short to have a reliable direction.
Vec3
vec3_normalize(const Vec3 vector)
{
    const f32 epsilon_squared = F32_EPSILON * F32_EPSILON;
    const f32 length_squared = vec3_length_squared(vector);

    if (length_squared <= epsilon_squared)
    {
        return vec3_make(0.0f, 0.0f, 0.0f);
    }

    f32 inverse_length = 1.0f / f32_square_root(length_squared);

    return vec3_make(
        vector.x * inverse_length,
        vector.y * inverse_length,
        vector.z * inverse_length
    );
}

// Builds an IVec2 from its components.
IVec2
ivec2_make(const s32 x,
           const s32 y)
{
    IVec2 vector;

    vector.x = x;
    vector.y = y;

    return vector;
}

// Adds two integer vectors component by component.
IVec2
ivec2_add(const IVec2 left,
          const IVec2 right)
{
    return ivec2_make(left.x + right.x, left.y + right.y);
}

// Subtracts one integer vector from another.
IVec2
ivec2_subtract(const IVec2 left,
               const IVec2 right)
{
    return ivec2_make(left.x - right.x, left.y - right.y);
}

// Builds an IVec3 from its components.
IVec3
ivec3_make(const s32 x,
           const s32 y,
           const s32 z)
{
    IVec3 vector;

    vector.x = x;
    vector.y = y;
    vector.z = z;

    return vector;
}
