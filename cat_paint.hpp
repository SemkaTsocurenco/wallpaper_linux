#pragma once
#include "cat.hpp"
#include "pet_paint.hpp"

struct CatGlyphs : PetGlyphs {
    static unsigned palette(char g) {
        switch (g) {
        case '#': return 0x50303a; // outline
        case '@': return 0x34202e; // eyes
        case '&': return 0x885047;
        case '+': return 0xffb467; // apricot
        case '=': return 0xe58954;
        case ':': return 0xffcf88;
        case '.': return 0xfff6df; // cream
        case '-': return 0xf3cfac;
        case '*': return 0xffffff;
        case 'u': return 0xffc7ad;
        case 'o': return 0xff9b98;
        case '%': return 0xf65c7e;
        default: return 0;
        }
    }
    void face(int x, int y, const Kitten &cat) {
        using A = Kitten::Action;
        bool happy = cat.action == A::Purr, asleep = cat.action == A::Nap;
        bool blink = asleep || cat.action == A::Groom || cat.action == A::Stretch ||
                     std::fmod(cat.clock, 4.7f) > 4.53f;
        bool flick = std::fmod(cat.clock, 6.3f) > 6.07f;
        paint(x, y - 1, R"(   ##               ##
  #::##           ##::#
  #::::#         #::::#
  #:oo+:#########:+oo:#
  #:ooo+::++=++::+ooo:#
  #+ooo++:++=++:++ooo+#
  #+oo++=++:=:++=++oo+#
  #+++++=++:::++=+++++#
 #::+++:++::.::++:+++::#
 #:++++++::...::++++++:#
 #++:::++:.....:++:::++#
#=++.................++=#
#++...................++#
#.......................#
#.......................#
 #.....................#
 #.....................#
  #-.................-#
   ##-.............-##
     ##-----------##
       ###########)");
        if (flick)
            paint(x + 1, y + 3, "##:\n#:oo\n #oo");
        int look = 0;
        if (cat.watching() && !blink && !happy) {
            float dx = (cat.targetX() - cat.x) * cat.dir - Kitten::headX;
            look = dx > 28 ? 1 : dx < -28 ? -1 : 0;
        }
        int up = cat.watching() && cat.targetY() < cat.y - 60 && !blink && !happy;
        for (int eye : {5, 16}) {
            if (happy)
                paint(x + eye, y + 11, " @@\n@  @");
            else if (blink)
                paint(x + eye, y + 12, "@  @\n @@");
            else
                paint(x + eye + look, y + 9 - up, " @@\n@*@@\n@@@@\n@@&@\n &&");
        }
        paint(x + 3, y + 14, "ooo             ooo\n u               u");
        paint(x + 10 + look, y + 13 - up, "# # #\n # #");
    }

    void profile(int x, int y, bool blink) {
        paint(x, y, R"(    ##         ##
   #::##      #:+#
   #:++:######:++#
   #:oo++::++=++:#
   #+ooo++:+++=+++#
  #++oo+++:+++==++#
  #:++++++::+++++++#
 #::+==+++++::+++++#
 #++++==+++++::+++::#
#=++++++++++++.....:#
#+++=+++++..........#
#+++++++...........&#
#++++++.............#
 #+++..............#
  #-..............##
   ##-...........-#
     ##---------##
       #########)");
        if (blink)
            paint(x + 12, y + 9, "@  @\n @@");
        else
            paint(x + 12, y + 7, " @@\n@*@@\n@@@@\n@@&@\n &&");
        paint(x + 9, y + 12, "ooo  #  #\n      ##");
    }

    // One cycle starts at paw contact. The planted paw travels backwards
    // relative to the body, then swings forward in a shallow arc.
    void leg(int x, int hip, float phase, bool front, bool far, const Kitten &cat) {
        using A = Kitten::Action;
        bool run = cat.action == A::Run;
        auto [reach, contact] = run ? Kitten::run : Kitten::walk;
        float t = phase - std::floor(phase);
        float swing = std::max(0.f, (t - contact) / (1 - contact));
        float dx = t < contact ? reach * (1 - 2 * t / contact) : -reach * std::cos(3.141593f * swing);
        float rise = std::sin(3.141593f * swing) * (run ? 4 : 2.5f);
        if (cat.action == A::Crouch || cat.action == A::Stretch || cat.action == A::Pounce) {
            dx = front ? 6 : cat.action == A::Stretch ? 0 : -5;
            rise = cat.action == A::Pounce ? 5 : 0;
        }
        int paw = 28 - int(std::round(rise));
        for (int y = hip; y < paw; ++y) {
            float u = float(y - hip) / (paw - hip);
            float bend = (front ? -1 : 1) * 4 * u * (1 - u);
            int offset = int(std::round(dx * u + bend));
            paint(x + offset, y, far ? "#===#" : y < hip + 3 ? "+++++" : "#+++#");
        }
        paint(x + int(std::round(dx)), paw,
              far ? "#---#\n#----#\n ####" : "#...#\n#...-#\n ####");
    }

    void swat(const Kitten &cat) {
        // Lift the paw to the chest, tap quickly, then fold it back down.
        auto ease = [](float t) {
            t = std::clamp(t, 0.f, 1.f);
            return t * t * (3 - 2 * t);
        };
        float lift = ease(std::min(cat.age, Kitten::batTime - cat.age) / Kitten::windup);
        float tap = ease((cat.age - Kitten::windup) / .1f) * ease((.38f - cat.age) / .13f);
        float dx = 2 * lift + (cat.pawX - 2) * tap;
        float dy = 4 - 6 * lift + (cat.pawY + 2) * tap;
        float bend = 8 * lift * (1 - .35f * tap);
        // Keep a bend at the elbow as the wrist turns out.
        for (bool outline : {true, false}) {
            for (int i = 0; i <= 10; ++i) {
                float t = i / 10.f;
                int x = 29 + int(std::round(dx * t));
                int y = 24 + int(std::round(dy * t + bend * t * (1 - t)));
                if (outline)
                    paint(x - 2, y - 2, " ###\n#####\n#####\n#####\n ###");
                else
                    paint(x - 1, y - 1, "+++\n+++\n+++");
            }
        }
        paint(28, 23, ".++\n.++\n.++");
        paint(26 + int(std::round(dx)), 22 + int(std::round(dy)),
              dy < 0 ? "  ###\n #o.o#\n#.....#\n#.ooo.#\n #---#\n  ###" :
                       "  ###\n #...#\n#.....#\n#....-#\n #---#\n  ###");
    }

    explicit CatGlyphs(const Kitten &cat) : PetGlyphs(cat.dir < 0, palette) {
        using A = Kitten::Action;
        bool nap = cat.action == A::Nap, run = cat.action == A::Run, jump = cat.action == A::Pounce;
        bool bat = cat.action == A::Bat && cat.age >= .03f && cat.age <= Kitten::batTime - .03f;
        bool stretch = cat.action == A::Stretch,
             purr = cat.action == A::Purr, groom = cat.action == A::Groom;
        bool walking = cat.action == A::Walk, crouch = cat.action == A::Crouch;
        int breath = std::sin(cat.clock * 2.8f) < -.25f;
        float angle = 6.283185f * cat.stride;
        float wave = std::sin(cat.clock * (purr ? 5 : 2.4f));
        if (nap) {
            paint(6, 15 + breath, R"(      ##########
    ##::+++==+++##
   #::+=++++=+++++#
  #++++==++++++++++#
 #==++++++++++++++++#
 #+++++++++++++++=++#
#=+++++++++++++++==++#
#+++++++++=++++++++++#
#++++++++++=+++++++++#
 #==+++++++++++++++##
  #################)");
            face(15, 9, cat);
            paint(6, 24, R"(#++++++#
#++++++######################
#++++++==+++==+++.....#.....#
 #++++++==+++==++.....#.....#
  #===++++++++++-----#-----#
   ########################)");
            return;
        }

        // Draw the tail behind the rump. The tip moves more than the base.
        bool low = walking || run || jump || stretch || crouch;
        int bob = jump ? -2 : stretch ? -1 : crouch ? 2 : 0;
        if (walking || run)
            bob = int(std::round(.5f * std::sin(2 * angle) - .5f));
        int tailX = low ? 12 : 13;
        int tailY = low ? 20 + bob : 27;
        for (bool outline : {true, false}) {
            for (int i = 0; i <= 16; ++i) {
                float t = i / 16.f;
                float curl = run || jump ? 1.45f : 2.48f;
                float sway = walking ? 1.5f * std::sin(angle - 2 * t) : wave;
                int x = tailX - int(std::round(9 * std::sin(curl * t) + sway * t));
                int y = tailY - int(std::round(t * (run || jump ? 5 + wave * 2 : 11 + wave)));
                if (outline)
                    paint(x - 2, y - 2, " ###\n#####\n#####\n#####\n ###");
                else
                    paint(x - 1, y - 1, i > 12 ? "...\n...\n..." :
                          i % 6 < 3 ? "===\n===\n===" : "+++\n+++\n+++");
            }
        }

        if (low) {
            int hip = 21 + bob;
            float fore = cat.stride + (run ? .5f : .38f);
            float far = run ? .1f : .5f;
            leg(13, hip, cat.stride + far, false, true, cat);
            leg(27, hip, fore + far, true, true, cat);
            paint(9, 13 + bob, R"(      ###############
    ##::+++==+++++++=##
   #::++=+++=++++++++++#
  #:++++=+++=+++++++++++#
 #::++++=+++++++++++++++#
 #++==+++++++++++++++...#
#++++==++++++++++++.....#
#++++++++++++++++.......#
#==+++++++++++..........#
 #+++++++++............#
  #++++++.............#
   #+++++------------#
    #################)");
            leg(12, hip, cat.stride, false, false, cat);
            leg(26, hip, fore, true, false, cat);
            int dip = stretch ? int(std::round(5 * std::sin(cat.age * 3.69f))) : 0;
            profile(21, crouch ? 10 : 5 + bob + dip, stretch || std::fmod(cat.clock, 4.7f) > 4.53f);
            return;
        }

        paint(11, 18, R"(       ############
     ##::++++++++++#
    #::++++++++++++#
   #:++==++-------++#
  #:++++++-.......-++#
 #++==++++.........++#
 #+++==++..........+++#
#++++++++..........+++#
#++++++++..........+++#
#==++++++..........++=#
 #+++++++----------==#
  ##===++==========##
    ###############)");
        if (!groom)
            paint(18, 25, " ++++-.\n #+++.\n #...-\n#.....#\n#....-#\n #---#\n  ###");
        if (!bat)
            paint(26, 25, " .+++#\n .+++#\n -...#\n#.....#\n#....-#\n #---#\n  ###");
        int lick = groom && std::sin(cat.age * 11) > 0;
        int lean = purr ? int(std::round(wave)) : groom ? -1 : 0;
        if (bat && cat.age > .12f && cat.age < .34f)
            lean = cat.pawY < -3 ? -1 : 1;
        face(13 + lean, 3 + (groom ? 1 + lick : breath), cat);
        if (groom) {
            paint(18, 24, "#++++#\n#++++#\n#+++=#\n ###");
            paint(18, 19 - lick * 2, "  ###\n #...#\n#.....#\n#.....#\n#....-#\n#---=#\n#+++#\n#+++#");
        } else if (bat) {
            swat(cat);
        } else if (purr) {
            paint(37, 2 + lean, " %% %%\n%o%%%%%\n%%%%%%%\n %%%%%\n  %%%\n   %");
        }
    }
};
