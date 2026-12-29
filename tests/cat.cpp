#include "../cat.hpp"
#include <iostream>
#include <stdexcept>

using A = Kitten::Action;
void check(bool ok, const char *message) {
    if (!ok)
        throw std::runtime_error(message);
}
int main() {
    for (int fps : {15, 30, 60}) {
        Kitten cat;
        auto move = [&](float x, float y) { cat.update(1600, 900, x, 900 - y, 1.f / fps); };
        bool leap = false, bat = false;
        for (int i = 0; i < fps * 3; i++) {
            move(1400, 440);
            leap |= cat.action == A::Pounce;
            bat |= cat.action == A::Bat;
        }
        check(leap && bat, "did not pounce and play");
        check(std::hypot(cat.x - 1400, cat.y - 440) < 90, "failed chase");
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
        std::cout << fps << " FPS OK\n";
    }
}
