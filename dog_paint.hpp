#pragma once
#include "dog.hpp"
#include "pet_paint.hpp"

struct DogGlyphs : PetGlyphs {
    static unsigned palette(char c) {
        switch (c) {
        case '#': return 0x39212c;
        case '@': return 0x211722;
        case '&': return 0x704036;
        case '=': return 0x893c25;
        case '+': return 0xba5128;
        case ':': return 0xe87b39;
        case '.': return 0xfff9ec;
        case '-': return 0xe7cbbc;
        case '*': return 0xffffff;
        case 'o': return 0xff9892;
        case '~': return 0x27aca7;
        case '$': return 0xffc749;
        case '%': return 0xea5169;
        default: return 0;
        }
    }

    void face(int x, int y, const Spaniel &dog, bool asleep) {
        bool happy = dog.action == Spaniel::Action::Happy;
        bool blink = asleep || std::fmod(dog.clock, 4.1f) > 3.94f;
        paint(x, y, R"(         #########
      ###:.......:###
     #::+++.:++.+++::#
    #::++++.+++.++++::#
   #::+++++.+==.+++++::#
   #++:+++++...+++++:++#
  #=++++++++...++++++++=#
  #++++::+++...+++::++++#
  #=+++++++.....+++++++=#
  #==++++++.....++++++==#
  #=++++++.......++++++=#
  #=+++++.........+++++=#
  #=++++...........++++=#
  #=++...............++=#
   #=.................=#
    #-...............-#
     ##--.........--##
       ###-------###
          #######)");
        // Feathered ears, with a warmer highlight along each fold.
        for (int side : {-1, 1}) {
            bool mirror = flipped;
            int ear = x;
            if (side > 0) {
                flipped = !flipped;
                ear = width - x - 27;
            }
            paint(ear - 2, y + 3, R"(    ####
   #:++=#
  #:+++=#
  #+++=#
 #+:++=#
 #+++=+#
 #+:++=#
#++:++=#
#+:++==#
#++=++=#
 #+:++=#
 #++=+=#
#++=++=#
#:++=+=#
 #=++==#
 #++==#
#=+===#
 ##=##
   #)");
            flipped = mirror;
        }
        int look = dog.tracking && dog.idle < 3 && (dog.mx - dog.x) * dog.dir > 48;
        int up = dog.tracking && dog.idle < 3 && dog.my < dog.y - 60;
        for (int eye : {6, 16}) {
            if (happy)
                paint(x + eye, y + 9, " @@@\n@   @");
            else if (blink)
                paint(x + eye, y + 10, "@   @\n @@@");
            else
                paint(x + eye + look, y + 8 - up, " @@@\n@**@@\n@*@@@\n@@&&@\n @@@");
        }
        paint(x + 11 + look, y + 12 - up, " @@@\n  @\n# @ #\n # #");
        if (!asleep && (happy || std::fmod(dog.clock, 5.f) < 3.f))
            paint(x + 11 + look, y + 15 - up, "#ooo#\n#o%%#\n ###");
    }

    void sideHead(int y, int flap, bool blink) {
        paint(22, y, R"(     ##########
   ##::+++....:##
  #::++++++....++#
 #++++++++++...++#
 #+++++++++++..+++#
 #==+++++++++...++#
 #==+++++++++....+#
 #==++++++++......###
 #==++++++.........@@#
 #==+++++...........@#
  #==+++...........-#
   #=++.......-#####
    #++.........##
     ##--------#
       ########)");
        paint(34, y + 5, blink ? "    \n@  @\n @@" : " @@\n@*@@\n@@&@\n @@");
        if (!blink)
            paint(37, y + 12, "#oo#\n ##");
        paint(20, y + 3 + flap, R"(    ######
   #:+++++#
  #:++:+++=#
 #::++++++=#
 #++:++=++=#
#++:++=+++=#
#++++=++:+=#
 #++=++:+=#
 #=++:++==#
#++:++=+=#
#=+++===#
 #==#==#
  ## ##)");
    }

    explicit DogGlyphs(const Spaniel &dog) : PetGlyphs(dog.dir < 0, palette) {
        using A = Spaniel::Action;
        bool moving = dog.action == A::Trot, bow = dog.action == A::Bow;
        bool sniff = dog.action == A::Sniff, nap = dog.action == A::Nap;
        int breath = std::sin(dog.clock * 3) < -.3f;
        if (nap) {
            paint(4, 20 + breath, R"(     ###################
   ##..:++++++..........##
  #.....+++++.............#
 #.....++++...............#
#....+++++.................#
#....+++++................-#
 #....+++...............--#
  #--.................--##
   #####################)");
            face(11, 11, dog, true);
            paint(13, 28,
                  " #######  #######\n#.......##.......#\n #-----#  #-----#\n  #####    #####");
            return;
        }
        bool side = moving || bow || sniff;
        float angle = dog.stride * 6.283185f;
        int bob = moving ? int(std::round(.8f * std::sin(2 * angle))) : 0;
        // A white-tipped plume with a flexible base.
        for (bool outline : {true, false})
            for (int i = 0; i <= 12; ++i) {
                float t = i / 12.f;
                int x = (side ? 11 : 15) - int(std::round(t * (side ? 9 : 12)));
                int y = (side ? 20 + bob : 26) -
                        int(std::round(t * (5 + 6 * std::sin(dog.wag)) + 2 * t * t));
                if (outline)
                    paint(x - 2, y - 2, " ###\n#####\n#####\n#####\n ###");
                else
                    paint(x - 1, y - 1, i < 6 ? "+++\n+++\n===" : "...\n...\n---");
            }
        if (side) {
            auto leg = [&](int x, float phase, bool far) {
                float t = phase - std::floor(phase);
                int step = moving
                               ? int(std::round(t < .5f ? 4 - 16 * t : 4 * std::cos(t * 6.283185f)))
                           : bow && x > 20 ? 6
                                           : 0;
                int lift = moving && t > .5f ? int(std::round(-3 * std::sin(t * 6.283185f))) : 0;
                for (int i = 0; i < 7 - lift; ++i)
                    paint(x + step * i / (7 - lift), 21 + i,
                          far     ? "#---#"
                          : i < 3 ? "....."
                                  : "#...#");
                paint(x + step, 28 - lift,
                      far ? "#----#\n#----#\n ####" : "#....#\n#....-#\n #####");
            };
            leg(13, dog.stride + .5f, true);
            leg(27, dog.stride, true);
            paint(8, 14 + bob, R"(     ################
   ##...:+++++.......##
  #::...+++++++.......##
 #+++...+++++++........#
 #++++...+++++.........#
#+++++....+++...........#
#++++...................#
#=+++..................-#
 #=++.................-#
  #---...---...---...-#
   ###################)");
            leg(11, dog.stride, false);
            leg(25, dog.stride + .5f, false);
            paint(27, 20 + bob, "~~~~~~\n~~~~~~\n  $$");
            int dip = sniff ? 8 + int(std::round(std::sin(dog.age * 8))) : bow ? 6 : 0;
            sideHead(6 + bob + dip, moving ? int(std::round(std::sin(angle))) : 0, sniff);
            return;
        }
        paint(12, 17, R"(      ############
    ##::+++.......##
   #::++++.........#
  #++++++..........-#
 #++++++...........-#
 #==+++.............#
#++==++.............#
#+++++...-.......-..#
#+++++...-.......-..#
#=+++++..-.......-..#
 #=+++...-.......-..#
 #-------#-------#--#
  ##################)");
        for (int paw : {18, 26})
            paint(paw, 25, " #....#\n #....#\n #....#\n#......#\n#......#\n #----#\n  ####");
        paint(18, 21, "~~~~~~~~~~~~~~\n~~~~~$$$~~~~~\n     $$$");
        face(11, 3 + breath, dog, false);
        if (dog.action == A::Happy)
            paint(36, 1 + breath, " %% %%\n%o%%%%%\n%%%%%%%\n %%%%%\n  %%%\n   %");
    }
};
