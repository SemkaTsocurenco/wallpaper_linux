#include "../cat.hpp"
#include <iostream>
#include <stdexcept>

using A = Kitten::Action;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
void checkPaw(int fps, float dir, float dx, float dy) {
    Kitten cat;
    cat.update(1600, 900, -1, -1, 0);
    float px = cat.x + dir * dx, py = cat.y + dy;
    bool tapped = false;
    for (int i = 0; i < fps; i++) {
        cat.update(1600, 900, px, 900 - py, 1.f / fps);
        if (cat.action != A::Bat)
            continue;
        tapped = true;
        check(cat.dir == dir, "wrong paw");
        check(std::hypot(cat.pawX, cat.pawY) < 9.01f, "overextended paw");
        float x = (7.5f + cat.pawX) * Kitten::pitch;
        float y = (6.5f + cat.pawY) * Kitten::pitch;
        check(std::hypot(x - dx, y - dy) < 3 * Kitten::pitch, "paw missed pointer");
    }
    check(tapped && cat.action == A::Watch, "did not tap and retract");
}
int main() {
    for (int fps : {15, 30, 60}) {
        for (float dir : {-1.f, 1.f}) {
            checkPaw(fps, dir, 46, -4);
            checkPaw(fps, dir, 45, 14);
            checkPaw(fps, dir, 38, 36);
        }
        Kitten interrupted;
        interrupted.update(1600, 900, 797, 310, .22f);
        check(interrupted.action == A::Bat, "no windup near the pointer");
        interrupted.update(1600, 900, -1, -1, 1.f / fps);
        check(interrupted.action == A::Watch || interrupted.age > Kitten::batTime - Kitten::windup,
              "failed to retract after losing the target");

        Kitten missed;
        missed.update(1600, 900, 1400, 460, 0);
        for (int i = 0; i < 2 * fps && missed.action != A::Pounce; i++)
            missed.update(1600, 900, 1400, 460, 1.f / fps);
        check(missed.action == A::Pounce, "missing jump before cursor exit");
        for (int i = 0; i < fps; i++) {
            missed.update(1600, 900, -1, -1, 1.f / fps);
            check(missed.action != A::Bat, "batted at empty space after landing");
        }

        Kitten cat;
        auto move = [&](float x, float y) { cat.update(1600, 900, x, 900 - y, 1.f / fps); };
        bool crouch = false, leap = false, bat = false;
        for (int i = 0; i < fps * 3; i++) {
            move(1400, 440);
            crouch |= cat.action == A::Crouch;
            leap |= crouch && cat.action == A::Pounce && cat.lift() > 30;
            bat |= leap && cat.action == A::Bat && cat.lift() == 0;
        }
        check(bat, "missing crouch, jump arc or landing");
        check(std::hypot(cat.x - 1400, cat.y - 440) < 90, "failed chase");
        for (int i = 0; i < fps; i++) {
            move(cat.x + 14 * cat.dir, cat.y - 12);
            check(cat.action != A::Purr && cat.action != A::Bat, "reacted to pointer resting on head");
        }
        for (int i = 0; i < fps; i++)
            move(cat.x + 31 * cat.dir + 9 * std::sin(i * .8), cat.y - 18);
        check(cat.action == A::Purr, "petting failed");
        for (int i = 0; i < 8 * fps; i++)
            move(-100, -100);
        check(cat.action == A::Nap, "not sleeping away from cursor");
        move(1000, 700);
        check(cat.action == A::Stretch, "no wake-up stretch");
        for (int i = 0; i < 40 * fps && !cat.exhausted; i++) {
            move(800 + 760 * std::sin(i * 1.6f / fps), 450 + 420 * std::cos(i * 1.6f / fps));
            check(cat.x >= 76 && cat.x <= 1524 && cat.y >= 94 && cat.y <= 822, "out of bounds");
        }
        check(cat.action == A::Nap && cat.exhausted, "no exhaustion");
        for (int i = 0; i < fps * 6; i++)
            move(1100, 230);
        check(cat.energy > .8f && !cat.exhausted, "failed recovery");

        // A portrait display without mouse input should still have a living pet.
        Kitten solo;
        bool groom = false, walk = false, sleep = false, stretch = false, caught = false;
        for (int i = 0; i < 28 * fps && !caught; ++i) {
            float previousX = solo.x;
            solo.update(540, 960, -5000, -5000, 1.f / fps);
            if (solo.action == A::Walk)
                check((solo.x - previousX) * solo.dir >= 0, "walk reversed before stopping");
            groom |= solo.action == A::Groom;
            walk |= groom && solo.action == A::Walk && solo.stride > 0;
            sleep |= walk && solo.action == A::Nap;
            stretch |= sleep && solo.action == A::Stretch && solo.brightness() > 0;
            caught |= stretch && solo.hunting && solo.action == A::Bat &&
                      std::hypot(solo.targetX() - solo.x, solo.targetY() - solo.y) < 70;
        }
        check(caught, "idle cat did not wake up and play with the firefly");
        solo.update(540, 960, 100, 300, 1.f / fps);
        check(!solo.hunting && solo.brightness() == 0, "pointer did not take priority");
        std::cout << fps << " FPS OK\n";
    }
}
