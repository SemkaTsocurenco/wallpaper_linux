#include "../dog.hpp"
#include <iostream>
#include <stdexcept>

using A = Spaniel::Action;
void check(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(why);
}

int main() {
    for (int fps : {15, 30, 60}) {
        Spaniel dog;
        auto move = [&](float x, float y) {
            dog.update(1600, 900, x, 900 - y, 1.f / fps);
            check(dog.x >= 80 && dog.x <= 1520 && dog.y >= 612 && dog.y <= 774, "left the meadow");
        };
        for (int i = 0; i < fps; ++i)
            move(-5000, 0);
        move(1250, 50);
        check(dog.action == A::Bow, "missing play bow");
        bool trotted = false;
        for (int i = 0; i < 2 * fps; ++i) {
            move(1250, 50);
            trotted |= dog.action == A::Trot && dog.stride > 0;
        }
        check(trotted && dog.x > 1180 && dog.action == A::Sit, "failed to follow");
        for (int i = 0; i < fps; ++i) {
            move(dog.x + 5, dog.y - 18);
            check(dog.action != A::Happy, "stationary pointer counted as petting");
        }
        for (int i = 0; i < fps; ++i)
            move(dog.x + 12 * std::sin(i * .6f), dog.y - 18);
        check(dog.action == A::Happy, "missed strokes");
        for (int i = 0; i < 2 * fps; ++i)
            move(740, 840);
        check(dog.x < 810 && dog.dir < 0, "failed to turn");
        Spaniel solo;
        bool sniff = false, walk = false, sleep = false, wake = false;
        for (int i = 0; i < 24 * fps; ++i) {
            solo.update(540, 960, -5000, 0, 1.f / fps);
            sniff |= solo.action == A::Sniff;
            walk |= sniff && solo.action == A::Trot;
            sleep |= walk && solo.action == A::Nap;
            wake |= sleep && solo.action == A::Bow;
            check(solo.x >= 80 && solo.x <= 820, "off portrait screen");
        }
        check(wake, "incomplete idle cycle");
        std::cout << fps << " FPS OK\n";
    }
}
