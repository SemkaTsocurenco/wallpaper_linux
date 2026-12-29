#pragma once
#include <algorithm>
#include <cmath>

// Coordinates are in a plane with a short side of 900 units, y pointing down.
// The chase uses real elapsed time, independent of the scenery speed.
struct Kitten {
    enum class Action { Watch, Run, Pounce, Bat, Purr, Nap, Stretch };
    Action action = Action::Watch;
    float x = 0, y = 0, vx = 0, vy = 0, mx = 0, my = 0, dir = 1;
    float energy = 1, age = 0, idle = 0, clock = 0, stride = 0, pet = 0, cooldown = 0;
    float leapX = 0, leapY = 0, endX = 0, endY = 0;
    bool initialized = false, tracking = false, exhausted = false;
    void enter(Action next) {
        action = next;
        age = 0;
        if (next != Action::Run)
            vx = vy = 0;
    }
    void step(float width, float height, float px, float py, float dt) {
        if (!initialized) {
            x = width * .47f;
            y = height * .64f;
            initialized = true;
        }
        const bool inside = px >= 0 && px < width && py >= 0 && py < height;
        auto move = std::hypot(px - mx, py - my);
        bool changed = inside && (!tracking || move > 1.5f);
        tracking = inside;
        mx = px;
        my = py;
        idle = changed ? 0 : idle + dt;
        clock += dt;
        age += dt;
        cooldown -= dt;
        float dx = px - x, dy = py - y;
        float range = std::hypot(dx, dy);
        bool touch = inside && std::hypot(dx - 31 * dir, dy + 18) < 48;
        pet = std::clamp(pet + dt * (touch && idle < .14f ? 2.8f : -.56f), 0.f, 1.f);
        if (action == Action::Pounce) {
            float f = std::min(1.f, age / .41f);
            float a = f * f * (3 - 2 * f);
            x = leapX + (endX - leapX) * a;
            y = leapY + (endY - leapY) * a;
            if (f >= 1) {
                enter(Action::Bat);
                cooldown = 1.6f;
            }
        } else if (action == Action::Nap) {
            energy = std::min(1.f, energy + dt * .19f);
            if ((exhausted && energy >= .98f) || (!exhausted && changed) ||
                (pet > .6f && energy > .38f)) {
                exhausted = false;
                enter(Action::Stretch);
            }
        } else if (action == Action::Stretch) {
            if (age > .85f)
                enter(Action::Watch);
        } else if (energy <= .05f || idle > 7.f) {
            exhausted = energy <= .05f;
            enter(Action::Nap);
        } else if (touch && pet > .18f) {
            if (action != Action::Purr)
                enter(Action::Purr);
            energy = std::min(1.f, energy + dt * .24f);
        } else if (action == Action::Bat && age < .55f) {
            energy -= dt * .05f;
        } else if (!inside || idle > 2.6f) {
            if (action != Action::Watch)
                enter(Action::Watch);
            energy = std::min(1.f, energy + dt * .09f);
        } else {
            if (std::abs(dx) > 24)
                dir = dx > 0 ? 1 : -1;
            float tx = std::clamp(px - 83 * dir, 118.f, width - 118);
            float ty = std::clamp(py - 12, 106.f, height - 83);
            float dist = std::hypot(tx - x, ty - y);
            if (dist < 15 || range < 61) {
                if (action != Action::Bat && cooldown <= 0) {
                    enter(Action::Bat);
                    cooldown = 1.22f;
                } else if (action != Action::Watch)
                    enter(Action::Watch);
                energy = std::min(1.f, energy + dt * .048f);
            } else if (dist < 165 && dist > 58 && cooldown <= 0 && action == Action::Run) {
                leapX = x;
                leapY = y;
                endX = tx;
                endY = ty;
                enter(Action::Pounce);
                energy -= .045f;
            } else {
                if (action != Action::Run)
                    enter(Action::Run);
                float speed = std::min(515.f + 310 * energy, dist * 6);
                float f = 1 - std::exp(-dt * 11);
                vx += ((tx - x) / dist * speed - vx) * f;
                vy += ((ty - y) / dist * speed - vy) * f;
                x += vx * dt;
                y += vy * dt;
                stride += dt * (8 + std::hypot(vx, vy) * .021f);
                energy -= dt * (.036f + speed * .000087f);
            }
        }
        energy = std::clamp(energy, 0.f, 1.f);
        x = std::clamp(x, 118.f, width - 118);
        y = std::clamp(y, 106.f, height - 83);
    }
    void update(int w, int h, float mouseX, float mouseY, float elapsed) {
        float unit = 900.f / std::min(w, h);
        float dt = std::clamp(elapsed, 0.f, .25f);
        int n = std::max(1, int(std::ceil(dt * 100)));
        for (int i = 0; i < n; ++i)
            step(w * unit, h * unit, mouseX * unit, (h - mouseY) * unit, dt / n);
    }
};
