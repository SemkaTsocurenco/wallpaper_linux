#pragma once
#include <algorithm>
#include <cmath>

// Like the kitten, each dog lives in its own 900-unit short-side plane.
struct Spaniel {
    enum class Action { Sit, Trot, Sniff, Bow, Happy, Nap };
    static constexpr float pitch = 3.25f;
    Action action = Action::Sit;
    float x = 0, y = 0, dir = 1, clock = 0, age = 0, stride = 0;
    float mx = 0, my = 0, idle = 0, strokes = 0, speed = 0, wag = 0;
    float goal = 0;
    bool tracking = false;

    void enter(Action next) {
        if (next == action)
            return;
        action = next;
        age = 0;
        speed = 0;
    }

    void trot(float tx, float ty, float pace, float dt) {
        float dx = tx - x, dy = ty - y;
        float distance = std::hypot(dx, dy);
        if (distance < 2) {
            enter(Action::Sit);
            return;
        }
        enter(Action::Trot);
        speed = std::min({pace, speed + dt * 1450, distance * 9});
        float step = std::min(distance, speed * dt);
        x += dx * step / distance;
        y += dy * step / distance;
        if (std::abs(dx) > 2)
            dir = dx > 0 ? 1 : -1;
        stride = std::fmod(stride + step / (16 * pitch), 1.f);
    }

    void update(int w, int h, float mouseX, float mouseY, float elapsed) {
        float unit = 900.f / std::min(w, h);
        float width = w * unit, height = h * unit;
        float dt = std::clamp(elapsed, 0.f, .25f);
        if (x == 0) {
            x = width * .5f;
            y = height * .735f;
        }
        float px = mouseX * unit, py = (h - mouseY) * unit;
        bool inside = px >= 0 && px < width && py >= 0 && py < height;
        float movement = std::hypot(px - mx, py - my);
        bool changed = inside && (!tracking || movement > .5f);
        auto head = [&](float u, float v) { return std::hypot(u - x - 5 * dir, v - y + 18) < 40; };
        bool touch = inside && head(px, py);
        if (touch && tracking && head(mx, my))
            strokes += .025f * std::min(movement, 12.f);
        strokes = std::clamp(strokes - dt * .7f, 0.f, 1.f);
        tracking = inside;
        mx = px;
        my = py;
        clock += dt;
        age += dt;
        idle = changed ? 0 : idle + dt;
        wag = std::fmod(wag + dt * (touch || action == Action::Happy ? 17
                                    : idle < 3                       ? 11
                                                                     : 4),
                        6.283185f);

        if (touch && strokes > .32f) {
            enter(Action::Happy);
        } else if (inside && idle < 3) {
            // Stay in the meadow and look up when the pointer is in the sky.
            float dx = px - x;
            if (!touch && std::abs(dx) > 30)
                dir = dx > 0 ? 1 : -1;
            float tx = std::clamp(px - dir * 55, 80.f, width - 80);
            float ty = std::clamp(py + 8, height * .68f, height * .86f);
            if (!touch && std::abs(dx) > (action == Action::Trot ? 60 : 88) &&
                std::abs(tx - x) > 3) {
                if (action == Action::Sit && age > .6f && idle < .15f)
                    enter(Action::Bow);
                if (action != Action::Bow || age > .35f)
                    trot(tx, ty, 305, dt);
            } else {
                enter(Action::Sit);
            }
        } else if (idle < 3) {
            enter(Action::Sit);
        } else if (action == Action::Bow && age < .5f) {
            // Hold the waking stretch before sniffing the meadow.
        } else if (idle < 5) {
            enter(Action::Sniff);
            dir = x < width * .35f ? 1 : x > width * .65f ? -1 : dir;
            goal = std::clamp(x + dir * (170 + 30 * std::sin(clock)), 80.f, width - 80);
        } else if (idle < 8) {
            trot(goal, height * .76f, 84, dt);
        } else if (idle < 10) {
            enter(Action::Sniff);
        } else if (idle < 12) {
            enter(Action::Sit);
        } else if (idle < 22) {
            enter(Action::Nap);
        } else {
            dir = -dir;
            idle = 3;
            enter(Action::Bow);
        }
    }
};
