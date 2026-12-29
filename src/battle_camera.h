#ifndef TA_BATTLE_CAMERA_H
#define TA_BATTLE_CAMERA_H

#include <math.h>
#include <stdint.h>

/* Mode 13 tracks the fighters with a moving look-at point. Limit the
 * low angle relative to that point without assuming a world floor. */
static inline float ta_battle_eye_height(float eye_y, float aim_y)
{
    const float min_y = aim_y - 0.35f;
    if (isfinite(eye_y) && isfinite(aim_y) && eye_y < min_y)
        return min_y;
    return eye_y;
}

/* Only follow a Guardian Strike after the attacker has stepped away.
 * During the impact camera turn the defender is already down, but the
 * two roots are still close. Scale the separation by the hero's height. */
static inline int ta_battle_tracks_return(uint32_t key, float dx, float dz, float height)
{
    if (key == 0x72707341u /* Aspr */ || key == 0x64777341u /* Aswd */)
        return 1;
    if (key != 0x72707346u /* Fspr */ || !(height > 0))
        return 0;

    const double distance_sq = (double)dx * dx + (double)dz * dz;
    return isfinite(distance_sq) && distance_sq >= 0.25 * height * height;
}

/* Mode 13 aims between two moving focus points.
 * When the defender falls, leave room for the returning attacker's torso
 * in the middle half of the image. Keep the eye, pitch and range intact. */
static inline int ta_battle_frame_return(const float eye[3], float aim[3],
                                         const float attacker[3], float attacker_height,
                                         float defender_height, float fov)
{
    if (!isfinite(attacker_height) || !isfinite(defender_height) ||
        attacker_height <= 0 || defender_height < 0 ||
        defender_height >= 0.60f * attacker_height ||
        !(fov >= 0.1745329f && fov <= 2.094396f))
        return 0;

    const double x = (double)aim[0] - eye[0], z = (double)aim[2] - eye[2];
    const double tx = (double)attacker[0] - eye[0], tz = (double)attacker[2] - eye[2];
    const double dot = x * tx + z * tz, cross = z * tx - x * tz;
    if (!isfinite(dot) || !isfinite(cross) || dot <= 0)
        return 0;

    const double yaw = atan2(cross, dot);
    const double margin = 0.25 * fov;
    if (fabs(yaw) <= margin)
        return 0;

    /* Ease in as the defender's focus drops from 60% to 35% of
     * the attacker's height above their respective roots. */
    const double weight = fmin(1.0, (0.60 - defender_height / attacker_height) / 0.25);
    const double turn = (yaw - copysign(margin, yaw)) * weight;
    const double c = cos(turn), s = sin(turn);
    aim[0] = (float)(eye[0] + x * c + z * s);
    aim[2] = (float)(eye[2] + z * c - x * s);
    return 1;
}

/* A blend that crosses the subject while reversing the view can show
 * empty scenery. Keep pans, tracking moves and side-on reversals. */
static inline int ta_battle_reverse_shot(const float old_eye[3], const float old_aim[3],
                                         const float eye[3], const float aim[3])
{
    double aa = 0, bb = 0, dd = 0, ab = 0, ad = 0, bd = 0;
    for (int i = 0; i < 3; ++i) {
        double a = (double)old_aim[i] - old_eye[i];
        double b = (double)aim[i] - eye[i];
        double d = (double)eye[i] - old_eye[i];
        aa += a * a;
        bb += b * b;
        dd += d * d;
        ab += a * b;
        ad += a * d;
        bd += b * d;
    }

    /* Require a turn over 120 degrees and both cameras looking along
     * the segment toward each other (direction cosine over 0.75). */
    return isfinite(aa) && isfinite(bb) && isfinite(dd) &&
           dd > 1.0 && ab < 0 && ab * ab > 0.25 * aa * bb &&
           ad > 0 && ad * ad > 0.5625 * aa * dd &&
           bd < 0 && bd * bd > 0.5625 * bb * dd;
}

#endif
