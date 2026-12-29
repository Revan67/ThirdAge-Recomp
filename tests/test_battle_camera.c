#include "battle_camera.h"
#include <stdio.h>

#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "camera check failed at line %d\n", __LINE__); return 1; \
} } while (0)

int main(void)
{
    const float left[] = {-4, 0, 0}, right[] = {4, 0, 0}, center[] = {0, 0, 0};
    const float nearby[] = {-3.5f, 0, 0}, forward[] = {8, 0, 0};
    const float up[] = {-4, 4, 0}, down[] = {4, -4, 0};
    const float oblique[] = {3, 2, 0}, invalid[] = {NAN, 0, 0};
    const float upper[] = {-3, 1, 0}, lower[] = {3, -1, 0};
    const float high_eye[] = {0, 2, 4}, low_eye[] = {0, -1, -4};
    const float behind[] = {-5, 0, 0};

    CHECK(fabsf(ta_battle_eye_height(-1.55f, 0) + 0.35f) < 1e-6f);
    CHECK(fabsf(ta_battle_eye_height(38, 40) - 39.65f) < 1e-5f);
    CHECK(ta_battle_eye_height(-0.2f, 0) == -0.2f);
    CHECK(ta_battle_eye_height(1, 0) == 1);
    CHECK(ta_battle_eye_height(1, NAN) == 1);
    CHECK(isnan(ta_battle_eye_height(NAN, 1)));

    CHECK(ta_battle_reverse_shot(left, center, right, center));
    CHECK(ta_battle_reverse_shot(high_eye, center, low_eye, center));
    CHECK(!ta_battle_reverse_shot(left, upper, right, lower));
    CHECK(!ta_battle_reverse_shot(left, behind, right, forward));
    CHECK(ta_battle_reverse_shot(right, center, left, center));
    CHECK(!ta_battle_reverse_shot(left, center, right, forward));
    CHECK(!ta_battle_reverse_shot(left, up, right, down));
    CHECK(!ta_battle_reverse_shot(left, center, right, oblique));
    CHECK(!ta_battle_reverse_shot(left, center, nearby, left));
    CHECK(!ta_battle_reverse_shot(left, left, right, center));
    CHECK(!ta_battle_reverse_shot(left, center, right, right));
    CHECK(!ta_battle_reverse_shot(left, center, left, up));
    CHECK(!ta_battle_reverse_shot(left, center, right, invalid));

    /* A 30-degree horizontal field leaves 7.5 degrees on either side
     * of center for a returning attacker. Check both turn directions. */
    const float fov = 0.52359878f, actor[] = {2, 1, 4}, mirror[] = {-2, 1, 4};
    const float edge[] = {0.1f, 1, 4}, rear[] = {1, 1, -4};
    float aim[] = {0, -0.4f, 7};
    CHECK(!ta_battle_frame_return(center, aim, actor, 1, 1, fov));
    CHECK(!ta_battle_frame_return(center, aim, edge, 1, 0.2f, fov));
    CHECK(!ta_battle_frame_return(center, aim, rear, 1, 0.2f, fov));
    CHECK(!ta_battle_frame_return(center, aim, invalid, 1, 0.2f, fov));
    CHECK(!ta_battle_frame_return(center, aim, actor, 1, 0.2f, NAN));
    CHECK(!ta_battle_frame_return(center, aim, actor, 0, 0, fov));
    CHECK(!ta_battle_frame_return(center, aim, actor, 1, -1, fov));
    CHECK(aim[0] == 0 && aim[1] == -0.4f && aim[2] == 7);
    CHECK(ta_battle_frame_return(center, aim, actor, 1, 0.2f, fov));
    const float turn = atan2f(actor[0], actor[2]) - fov / 4;
    CHECK(fabsf(atan2f(aim[0], aim[2]) - turn) < 1e-6f);
    CHECK(aim[1] == -0.4f && fabsf(hypotf(aim[0], aim[2]) - 7) < 1e-6f);
    float partial[] = {0, 0, 5};
    CHECK(ta_battle_frame_return(center, partial, mirror, 1, 0.475f, fov));
    CHECK(fabsf(atan2f(partial[0], partial[2]) + turn / 2) < 1e-6f);

    /* Keep the impact turn intact while the fighters overlap. */
    CHECK(!ta_battle_tracks_return(0x72707346u, 0.1f, 0.1f, 1.2f));
    CHECK(ta_battle_tracks_return(0x72707346u, -0.6f, 0, 1.2f));
    CHECK(ta_battle_tracks_return(0x72707346u, 0, 1, 1.2f));
    CHECK(!ta_battle_tracks_return(0x72707346u, 0, 1, 3));
    CHECK(!ta_battle_tracks_return(0x72707346u, NAN, 1, 1));
    CHECK(!ta_battle_tracks_return(0x72707346u, 1, 1, 0));
    CHECK(ta_battle_tracks_return(0x72707341u, 0, 0, 1));
    CHECK(ta_battle_tracks_return(0x64777341u, 0, 0, 1));
    CHECK(!ta_battle_tracks_return(0x74636956u, 2, 2, 1)); /* Victory */
    CHECK(!ta_battle_tracks_return(0x31736F49u, 2, 2, 1)); /* Orc attack */

    /* A reversing shot can turn away from the hero before impact.
     * Start following only after the other subject falls. */
    const float hero[] = {-1, 1, 3};
    float recovery[] = {0, -0.5f, 6};
    CHECK(!ta_battle_frame_return(center, recovery, hero, 1.2f, 1.1f, 0.52f));
    CHECK(recovery[0] == 0 && recovery[2] == 6);
    CHECK(ta_battle_frame_return(center, recovery, hero, 1.2f, 0.16f, 0.52f));
    CHECK(fabsf(atan2f(recovery[0], recovery[2]) - atan2f(-1, 3) - 0.13f) < 1e-6f);
    CHECK(recovery[1] == -0.5f && fabsf(hypotf(recovery[0], recovery[2]) - 6) < 1e-6f);

    puts("Battle camera checks passed");
    return 0;
}
