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

// Niveaux Sokoban (max 12 colonnes x 10 lignes). Generes puis verifies
// solvables par un solveur (poussees minimales indiquees en commentaire).
//   '#' mur   ' ' sol   '.' cible   '$' caisse   '*' caisse sur cible
//   '@' joueur   '+' joueur sur cible   lignes separees par '|'
static const char *const SOKOBAN_LEVELS[] = {
    // 1 caisse(s), >= 4 poussees
    "############|# .    @   #|#  # #     #|#          #|#  $       #|#          #|#          #|#          #|#          #|############",
    // 2 caisse(s), >= 5 poussees
    "########|##  .  #|#    # #|#  $@# #|#  $ . #|########",
    // 2 caisse(s), >= 6 poussees
    "#######|#   # #|#$@  .#|#.    #|#   # #|#     #|#   $ #|#     #|#######",
    // 3 caisse(s), >= 4 poussees
    "#######|#  #*@#|#    $#|#     #|#     #|#  ##.#|#    ##|# $.  #|#######",
    // 3 caisse(s), >= 4 poussees
    "###########|#@        #|#  #  $   #|#  # .$  *#|#    # .  #|###########",
    // 3 caisse(s), >= 5 poussees
    "######|#@   #|# $ $#|#.$#.#|#  . #|######",
    // 4 caisse(s), >= 4 poussees
    "########|#.     #|#$ @   #|#    $ #|#  $ . #|#*  .  #|########",
    // 4 caisse(s), >= 5 poussees
    "#######|# .   #|# $.$ #|#    ##|#   * #|#  .$@#|#######",
    // 4 caisse(s), >= 6 poussees
    "######|#    #|#   @#|#. $.#|#*$$.#|#    #|######",
    // 3 caisse(s), >= 9 poussees
    "############|# #        #|#@     #   #|#  #   # $ #|# .  #     #|#    .   . #|# $        #|# $        #|#          #|############",
    // 4 caisse(s), >= 7 poussees
    "##########|#    .   #|#    $   #|#   $  * #|#       .#|#        #|#@     $.#|#        #|##########",
    // 5 caisse(s), >= 6 poussees
    "##########|# . $+$.*#|#    $$  #|#        #|#     .  #|##########",
    // 4 caisse(s), >= 9 poussees
    "#########|#   @   #|# $ .$  #|#   #  .#|#   #  $#|# $     #|#.      #|# .     #|#########",
    // 4 caisse(s), >= 11 poussees
    "############|##       # #|# #    . $ #|# $  $.    #|#.        .#|# # ###$#  #|#         @#|############",
    // 3 caisse(s), >= 14 poussees
    "#########|#      @#|#    $$ #|#  #   ##|#   $#  #|#     . #|#.   .  #|#########",
    // 4 caisse(s), >= 14 poussees
    "#######|# .   #|#    .#|#  $ .#|# # . #|# $$$@#|#     #|#######",
    // 4 caisse(s), >= 14 poussees
    "#########|#  . ## #|#       #|#  . .$ #|#+      #|# $  $$ #|#     # #|#########",
    // 4 caisse(s), >= 15 poussees
    "#########|#   @   #|#  $ * .#|#  ###  #|# $#.   #|#   # $.#|#########",
    // 5 caisse(s), >= 14 poussees
    "#######|#   . #|# $ $ #|#     #|##   @#|#   $*#|#   . #|# $  .#|#    .#|#######",
    // 5 caisse(s), >= 14 poussees
    "########|#     .#|# $    #|# $  $ #|# $ $ +#|#..   .#|########",
    // 5 caisse(s), >= 14 poussees
    "#########|#     ..#|#    $ .#|# $$*$  #|##@ .#  #|#########",
    // 5 caisse(s), >= 15 poussees
    "########|#      #|# $$$$ #|#+.    #|#.#    #|# .  * #|#      #|########",
    // 5 caisse(s), >= 16 poussees
    "#########|#       #|# *$$$$ #|#  .   @#|#    .  #|#..     #|#########",
    // 6 caisse(s), >= 15 poussees
    "########|#.     #|# $  $.#|#. #  .#|# $#$###|#.$@$ .#|########",
};

static constexpr int SOKOBAN_LEVEL_COUNT = sizeof(SOKOBAN_LEVELS) / sizeof(SOKOBAN_LEVELS[0]);

#endif // YANCHY_SOKOBANLEVELS_H
