#pragma once
#include <algorithm>
#include <cmath>

// Coordinates are in a plane with a short side of 900 units, y pointing down.
// The kitten uses real elapsed time, independent of the scenery speed.
struct Kitten {
    enum class Action { Watch, Walk, Run, Crouch, Pounce, Bat, Purr, Groom, Nap, Stretch };
    static constexpr float jumpTime = .34f, batTime = .5f, windup = .12f, attention = 2.6f;
    // Reach in sprite cells and the fraction of a stride spent on the ground.
    struct Gait {
        float reach, contact;
        constexpr float length() const { return 2 * reach * pitch / contact; }
    };
    static constexpr float pitch = 3.f;
    static constexpr Gait walk{4, .55f}, run{6, .26f};
    static constexpr float headX = 11, headY = -17;
    static constexpr float side = 76, top = 94, bottom = 78;
    Action action = Action::Watch;
    float x = 0, y = 0, vx = 0, vy = 0, mx = 0, my = 0, dir = 1;
    float energy = 1, age = 0, idle = 0, clock = 0, stride = 0, pet = 0, cooldown = 0;
    float startX = 0, startY = 0, endX = 0, endY = 0;
    float pawX = 0, pawY = 0;
    float lightX = 0, lightY = 0, napTime = 0, reaction = 0;
    bool hunting = false;
    bool initialized = false, tracking = false, exhausted = false;

    void enter(Action next) {
        if (next == action)
            return;
        action = next;
        age = 0;
        vx = vy = 0;
        if (next == Action::Nap)
            napTime = 13 + 4 * std::sin(clock);
    }
    float lift() const {
        if (action != Action::Pounce)
            return 0;
        float t = age / jumpTime;
        return 4 * t * (1 - t) * 32;
    }
    float targetX() const { return hunting ? lightX + 6 * std::sin(5 * idle) : mx; }
    float targetY() const { return hunting ? lightY + 5 * std::cos(7 * idle) : my; }
    float brightness() const {
        return hunting ? std::min(idle, attention - idle) : 0;
    }
    bool watching() const { return (tracking || hunting) && idle < attention; }

    bool onHead(float px, float py) const {
        return std::hypot(px - x - headX * dir, py - y - headY) < 36;
    }

    // Aim in sprite cells relative to the shoulder. Commit to one short
    // swipe so a fleeing target can't pull the paw across the screen.
    bool aimPaw() {
        float px = targetX(), py = targetY();
        float u = (px - x) * dir / pitch - 7.5f;
        float v = (py - y) / pitch - 6.5f;
        float distance = std::hypot(u, v);
        if (!watching() || onHead(px, py) || u < 0 || v > 7 || distance > 11.5f)
            return false;
        float scale = 9.f / std::max(9.f, distance);
        pawX = u * scale;
        pawY = std::min(4.f, v * scale);
        return true;
    }

    void runTo(float tx, float ty, float speed, float dt) {
        float dx = tx - x, dy = ty - y;
        float scale = std::min(6.f, speed / std::max(1.f, std::hypot(dx, dy)));
        float f = 1 - std::exp(-dt * 12);
        vx += (dx * scale - vx) * f;
        vy += (dy * scale - vy) * f;
        x += vx * dt;
        y += vy * dt;
        // Feet keep pace with distance travelled, even when slowing down.
        float distance = std::hypot(vx, vy) * dt;
        stride = std::fmod(stride + distance / run.length(), 1.f);
        energy -= dt * .036f + distance * .000087f;
    }
    void rest(float width, float height, float dt) {
        energy = std::min(1.f, energy + dt * .09f);
        if (idle >= 7) {
            enter(Action::Nap);
        } else if (idle < attention) {
            enter(Action::Watch);
        } else if (idle < 4.3f) {
            enter(Action::Groom);
        } else if (idle < 6.6f) {
            if (action != Action::Walk) {
                enter(Action::Walk);
                // Take a short stroll, favouring the grass in the lower part of the scene.
                dir = x < width * .25f ? 1 : x > width * .75f ? -1 : -dir;
                startX = x;
                startY = y;
                endX = std::clamp(x + dir * (145 + 24 * std::sin(clock * 2)), side, width - side);
                endY = y + std::clamp(height * .79f - y, -26.f, 26.f);
            }
            // Ease into a stroll and come to rest without overshooting.
            float t = std::min(age / 2.3f, 1.f);
            float progress = t * t * (3 - 2 * t);
            x = startX + (endX - startX) * progress;
            y = startY + (endY - startY) * progress;
            stride = std::fmod(std::abs(x - startX) / walk.length(), 1.f);
        } else {
            enter(Action::Watch);
        }
    }
    void chase(float width, float height, float dt) {
        float px = targetX(), py = targetY();
        float dx = px - x, dy = py - y;
        if (std::abs(dx) > 24)
            dir = dx > 0 ? 1 : -1;
        // Land with the target beside the front paw. Aim for the centre of
        // the firefly's small orbit rather than chasing each oscillation.
        float tx = std::clamp((hunting ? lightX : px) - 45 * dir, side, width - side);
        float ty = std::clamp((hunting ? lightY : py) - 14, top, height - bottom);
        float dist = std::hypot(tx - x, ty - y);
        // Stop closer than we start so small mouse movements don't restart the run.
        float reach = action == Action::Run ? 59 : 72;
        if (reaction > 0) {
            enter(Action::Watch);
        } else if (dist < 12 || std::hypot(dx, dy) < reach) {
            if (cooldown <= 0 && idle < .3f && aimPaw()) {
                enter(Action::Bat);
                cooldown = 1.22f;
            } else {
                enter(Action::Watch);
            }
            energy = std::min(1.f, energy + dt * .048f);
        } else if (dist < 136 && dist > 55 && cooldown <= 0 && action == Action::Run) {
            startX = x;
            startY = y;
            endX = tx;
            endY = ty;
            enter(Action::Crouch);
            energy -= .045f;
        } else {
            enter(Action::Run);
            runTo(tx, ty, 460 + 275 * energy, dt);
        }
    }
    void step(float width, float height, float px, float py, float dt) {
        if (!initialized) {
            x = width * .47f;
            y = height * .64f;
            initialized = true;
        }
        const bool inside = px >= 0 && px < width && py >= 0 && py < height;
        float move = std::hypot(px - mx, py - my);
        bool changed = inside && (!tracking || move > .5f);

        // Count strokes across the head, not time spent parked over it.
        bool touch = inside && onHead(px, py);
        if (touch && tracking && onHead(mx, my))
            pet += std::min(move, 9.f) * .023f;
        pet = std::clamp(pet - dt * .65f, 0.f, 1.f);
        if (changed && (idle >= attention || !tracking))
            reaction = .16f;
        reaction -= dt;
        tracking = inside;
        mx = px;
        my = py;
        idle = changed ? 0 : idle + dt;
        if (changed || idle >= attention)
            hunting = false;
        clock += dt;
        age += dt;
        cooldown -= dt;
        if (action == Action::Crouch) {
            if (age >= .16f)
                enter(Action::Pounce);
        } else if (action == Action::Pounce) {
            float t = std::min(1.f, age / jumpTime);
            x = startX + (endX - startX) * t;
            y = startY + (endY - startY) * t;
            if (t >= 1) {
                enter(aimPaw() ? Action::Bat : Action::Watch);
                cooldown = 1.6f;
            }
        } else if (action == Action::Nap) {
            energy = std::min(1.f, energy + dt * .19f);
            if ((exhausted && energy >= .98f) || (!exhausted && (changed || age > napTime)) ||
                (pet > .6f && energy > .38f)) {
                exhausted = false;
                // A firefly can wake the cat even with pointer input disabled.
                if (idle >= attention) {
                    hunting = true;
                    idle = 0;
                    float direction = x < width * .32f ? 1 : x > width * .68f ? -1 : dir;
                    lightX = x + direction * (226 + 32 * std::sin(clock));
                    lightY = std::clamp(y - 42 + 38 * std::cos(clock), 100.f, height - 90);
                }
                enter(Action::Stretch);
            }
        } else if (action == Action::Stretch) {
            if (age > .85f)
                enter(Action::Watch);
        } else if (energy <= .05f) {
            exhausted = true;
            enter(Action::Nap);
        } else if (touch && pet > .35f) {
            enter(Action::Purr);
            energy = std::min(1.f, energy + dt * .24f);
        } else if (action == Action::Bat && age < batTime) {
            if (age < windup && !aimPaw())
                age = batTime - age; // Fold the paw back if the target left during the lift.
            energy -= dt * .05f;
        } else if (!watching()) {
            rest(width, height, dt);
        } else {
            chase(width, height, dt);
        }
        energy = std::clamp(energy, 0.f, 1.f);
        x = std::clamp(x, side, width - side);
        y = std::clamp(y, top, height - bottom);
    }
    void update(int w, int h, float mouseX, float mouseY, float elapsed) {
        float unit = 900.f / std::min(w, h);
        float dt = std::clamp(elapsed, 0.f, .25f);
        int n = std::max(1, int(std::ceil(dt * 100)));
        for (int i = 0; i < n; ++i)
            step(w * unit, h * unit, mouseX * unit, (h - mouseY) * unit, dt / n);
    }
};
