/*

This file is part of Yanchy.
Copyright 2026, Yanas <sebastien.motala@gmail.com>

Yanchy is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

Yanchy is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Yanchy. If not, see <http://www.gnu.org/licenses/>.

*/
#ifndef YANCHY_SOKOBANLEVELS_H
#define YANCHY_SOKOBANLEVELS_H

// Sokoban levels (max 12 columns x 10 rows). Generated then verified
// solvable by a solver (minimum push counts given in comments).
//   '#' wall   ' ' floor   '.' goal   '$' box   '*' box on goal
//   '@' player   '+' player on goal   lines separated by '|'
static const char *const SOKOBAN_LEVELS[] = {
    // 1 box(es), >= 4 pushes
    "############|# .    @   #|#  # #     #|#          #|#  $       #|#          #|#          #|#          #|#          #|############",
    // 2 box(es), >= 5 pushes
    "########|##  .  #|#    # #|#  $@# #|#  $ . #|########",
    // 2 box(es), >= 6 pushes
    "#######|#   # #|#$@  .#|#.    #|#   # #|#     #|#   $ #|#     #|#######",
    // 3 box(es), >= 4 pushes
    "#######|#  #*@#|#    $#|#     #|#     #|#  ##.#|#    ##|# $.  #|#######",
    // 3 box(es), >= 4 pushes
    "###########|#@        #|#  #  $   #|#  # .$  *#|#    # .  #|###########",
    // 3 box(es), >= 5 pushes
    "######|#@   #|# $ $#|#.$#.#|#  . #|######",
    // 4 box(es), >= 4 pushes
    "########|#.     #|#$ @   #|#    $ #|#  $ . #|#*  .  #|########",
    // 4 box(es), >= 5 pushes
    "#######|# .   #|# $.$ #|#    ##|#   * #|#  .$@#|#######",
    // 4 box(es), >= 6 pushes
    "######|#    #|#   @#|#. $.#|#*$$.#|#    #|######",
    // 3 box(es), >= 9 pushes
    "############|# #        #|#@     #   #|#  #   # $ #|# .  #     #|#    .   . #|# $        #|# $        #|#          #|############",
    // 4 box(es), >= 7 pushes
    "##########|#    .   #|#    $   #|#   $  * #|#       .#|#        #|#@     $.#|#        #|##########",
    // 5 box(es), >= 6 pushes
    "##########|# . $+$.*#|#    $$  #|#        #|#     .  #|##########",
    // 4 box(es), >= 9 pushes
    "#########|#   @   #|# $ .$  #|#   #  .#|#   #  $#|# $     #|#.      #|# .     #|#########",
    // 4 box(es), >= 11 pushes
    "############|##       # #|# #    . $ #|# $  $.    #|#.        .#|# # ###$#  #|#         @#|############",
    // 3 box(es), >= 14 pushes
    "#########|#      @#|#    $$ #|#  #   ##|#   $#  #|#     . #|#.   .  #|#########",
    // 4 box(es), >= 14 pushes
    "#######|# .   #|#    .#|#  $ .#|# # . #|# $$$@#|#     #|#######",
    // 4 box(es), >= 14 pushes
    "#########|#  . ## #|#       #|#  . .$ #|#+      #|# $  $$ #|#     # #|#########",
    // 4 box(es), >= 15 pushes
    "#########|#   @   #|#  $ * .#|#  ###  #|# $#.   #|#   # $.#|#########",
    // 5 box(es), >= 14 pushes
    "#######|#   . #|# $ $ #|#     #|##   @#|#   $*#|#   . #|# $  .#|#    .#|#######",
    // 5 box(es), >= 14 pushes
    "########|#     .#|# $    #|# $  $ #|# $ $ +#|#..   .#|########",
    // 5 box(es), >= 14 pushes
    "#########|#     ..#|#    $ .#|# $$*$  #|##@ .#  #|#########",
    // 5 box(es), >= 15 pushes
    "########|#      #|# $$$$ #|#+.    #|#.#    #|# .  * #|#      #|########",
    // 5 box(es), >= 16 pushes
    "#########|#       #|# *$$$$ #|#  .   @#|#    .  #|#..     #|#########",
    // 6 box(es), >= 15 pushes
    "########|#.     #|# $  $.#|#. #  .#|# $#$###|#.$@$ .#|########",
    // 6 box(es), >= 14 pushes
    "########|#      #|# $   $#|#  $$ .#|#    ..#|#@  **.#|########",
    // 4 box(es), >= 14 pushes
    "########|#      #|#    $ #|# $$   #|#    . #|# $ .+.#|########",
    // 4 box(es), >= 14 pushes
    "#########|# . #   #|#.. #   #|# *     #|# $   $@#|#$  #   #|#   #   #|#########",
    // 4 box(es), >= 14 pushes
    "########|#   @  #|# $  $ #|#$   $ #|# .    #|#...   #|########",
    // 6 box(es), >= 14 pushes
    "#########|#   #   #|# $ #   #|#  $    #|#       #|#***#   #|#+*.#   #|#########",
    // 6 box(es), >= 16 pushes
    "#########|#   #   #|# $ #   #|#       #|#* $$   #|#.* # @ #|#..*#   #|#########",
    // 4 box(es), >= 16 pushes
    "##########|#  .$    #|#. ####  #|#.$ *   @#|#$ ####  #|#        #|##########",
    // 4 box(es), >= 16 pushes
    "##########|# $    . #|#  ####.+#|# $    * #|#  ####$ #|#        #|##########",
    // 4 box(es), >= 16 pushes
    "########|#      #|# $   $#|# $    #|# $  . #|#  @...#|########",
    // 4 box(es), >= 16 pushes
    "#########|#.. $ $ #|#.#   # #|#.    $ #|# #   # #|#       #|#$#   # #|#     @ #|#########",
    // 4 box(es), >= 16 pushes
    "########|#      #|# $   @#|# $ $  #|#    ..#|#  $ ..#|########",
    // 5 box(es), >= 16 pushes
    "#########|# $ $...#|# #   #.#|# $    *#|# #   # #|#       #|# #   #$#|#      @#|#########",
    // 4 box(es), >= 17 pushes
    "#########|#       #|# # $ # #|#    $ $#|# #   # #|#    @  #|# #  .# #|# $  ...#|#########",
    // 5 box(es), >= 17 pushes
    "##########|#        #|# # # #  #|#*.@ $$  #|#.# # #  #|#.*    $ #|##########",
    // 4 box(es), >= 17 pushes
    "##########|#.. @  $ #|#.# # #  #|#*  $  $ #|# # # #  #|#        #|##########",
    // 5 box(es), >= 18 pushes
    "##########|#.       #|#  ####$ #|# $ @  $ #|#* ####..#|#   $  . #|##########",
    // 3 box(es), >= 18 pushes
    "##########|#        #|# $ $ $  #|#        #|#      . #|#      . #|#      . #|#  @     #|##########",
    // 4 box(es), >= 19 pushes
    "##########|#        #|# # # #  #|#*   $$$ #|#.# # #  #|#.. @    #|##########",
};

static constexpr int SOKOBAN_LEVEL_COUNT = sizeof(SOKOBAN_LEVELS) / sizeof(SOKOBAN_LEVELS[0]);

#endif // YANCHY_SOKOBANLEVELS_H
