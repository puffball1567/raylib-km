// Prints the results of raylib's raymath.h and rcamera.h functions for the
// arguments support.km computes, one call on each line. Only headers are
// compiled, so no raylib library is needed.

#include <math.h>
#include <stdbool.h>
#include <stdio.h>

#include "raylib.h"

#define RAYMATH_STATIC_INLINE
#include "raymath.h"

// UpdateCamera, which is not called here, reads the input through these.
Vector2 GetMouseDelta(void) { return (Vector2){ 0 }; }
float GetMouseWheelMove(void) { return 0; }
bool IsKeyDown(int key) { (void)key; return false; }
bool IsKeyPressed(int key) { (void)key; return false; }
bool IsMouseButtonDown(int button) { (void)button; return false; }
bool IsGamepadAvailable(int gamepad) { (void)gamepad; return false; }
float GetGamepadAxisMovement(int gamepad, int axis) { (void)gamepad; (void)axis; return 0; }
float GetFrameTime(void) { return 0; }

#define RL_CULL_DISTANCE_NEAR 0.05
#define RL_CULL_DISTANCE_FAR 4000.0
#define RCAMERA_IMPLEMENTATION
#include "rcamera.h"

#define CASES 24

static int kind(int i) { return i%4; }

static float sample(int i, int p, int k) {
    if (kind(i) == 2) p = 0;
    if ((kind(i) == 3) && (p%2 == 1)) return -sample(i, 0, k);
    return (float)((i*37 + p*17 + k*7)%41 - 20)/8;
}

static float floatAt(int i, int p) {
    float value = sample(i, p, 0);
    return (kind(i) == 1)? fabsf(value)/2.5f : value;
}

static double doubleAt(int i, int p) { return sample(i, p, 0); }

static bool boolAt(int i, int p) { return (i/4 + p)%2 == 0; }

static Vector2 vector2At(int i, int p) {
    Vector2 v = { sample(i, p, 0), sample(i, p, 1) };
    if (kind(i) == 1) {
        float length = sqrtf(v.x*v.x + v.y*v.y);
        v.x /= length;
        v.y /= length;
    }
    return v;
}

static Vector3 vector3At(int i, int p) {
    Vector3 v = { sample(i, p, 0), sample(i, p, 1), sample(i, p, 2) };
    if (kind(i) == 1) {
        float length = sqrtf(v.x*v.x + v.y*v.y + v.z*v.z);
        v.x /= length;
        v.y /= length;
        v.z /= length;
    }
    return v;
}

static Vector4 vector4At(int i, int p) {
    Vector4 v = { sample(i, p, 0), sample(i, p, 1), sample(i, p, 2), sample(i, p, 3) };
    if (kind(i) == 1) {
        float length = sqrtf(v.x*v.x + v.y*v.y + v.z*v.z + v.w*v.w);
        v.x /= length;
        v.y /= length;
        v.z /= length;
        v.w /= length;
    }
    return v;
}

static Quaternion quaternionAt(int i, int p) { return vector4At(i, p); }

static Matrix matrixAt(int i, int p) {
    if (kind(i) == 1) return MatrixCompose(vector3At(i, p), quaternionAt(i, p + 1), (Vector3){ 0.5f, 1.5f, 2 });
    return (Matrix){
        sample(i, p, 0) + 8, sample(i, p, 1), sample(i, p, 2), sample(i, p, 3),
        sample(i, p, 4), sample(i, p, 5) + 8, sample(i, p, 6), sample(i, p, 7),
        sample(i, p, 8), sample(i, p, 9), sample(i, p, 10) + 8, sample(i, p, 11),
        sample(i, p, 12), sample(i, p, 13), sample(i, p, 14), sample(i, p, 15) + 8
    };
}

static Camera cameraAt(int i, int p) {
    Camera camera = {
        .position = { 4 + sample(i, p, 0), 3, 5 },
        .target = { 0, sample(i, p, 1)/4, 0 },
        .up = { 0, 1, 0 },
        .fovy = 45,
        .projection = CAMERA_PERSPECTIVE
    };
    if (i%3 == 1) {
        camera.up = (Vector3){ 1, 0, 0 };
        camera.projection = CAMERA_ORTHOGRAPHIC;
    }
    if (i%3 == 2) camera.up = (Vector3){ 0.25f, 0, 1 };
    return camera;
}

static void begin(const char *name, int i) { printf("%s#%d", name, i); }
static void end(void) { printf("\n"); }

// NaN and infinities are written the same way on every C library.
static void putFloat(float value) {
    if (isnan(value)) printf(" nan");
    else if (isinf(value)) printf(value > 0? " inf" : " -inf");
    else printf(" %.9g", value);
}
static void putInt(int value) { printf(" %d", value); }
static void putFloats(const float *values, int count) { for (int i = 0; i < count; i++) putFloat(values[i]); }
static void putFloat3(float3 value) { putFloats(value.v, 3); }
static void putFloat16(float16 value) { putFloats(value.v, 16); }
static void putVector2(Vector2 v) { putFloat(v.x); putFloat(v.y); }
static void putVector3(Vector3 v) { putFloat(v.x); putFloat(v.y); putFloat(v.z); }
static void putVector4(Vector4 v) { putFloat(v.x); putFloat(v.y); putFloat(v.z); putFloat(v.w); }
static void putQuaternion(Quaternion q) { putVector4(q); }
static void putMatrix(Matrix m) {
    float values[16] = { m.m0, m.m1, m.m2, m.m3, m.m4, m.m5, m.m6, m.m7, m.m8, m.m9, m.m10, m.m11, m.m12, m.m13, m.m14, m.m15 };
    putFloats(values, 16);
}
static void putCamera(Camera camera) { putVector3(camera.position); putVector3(camera.target); putVector3(camera.up); }

#include "reference_cases.h"

int main(void) {
    run_cases();
    return 0;
}
