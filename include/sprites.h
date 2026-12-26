#pragma once
#include <stdint.h>
#include <iterator>
#include "anim.h"

// Standing orange kitten, hand-made pixel art (32 x 40).
// Each pixel is an index into CAT_PALETTE. Index 0 = transparent.
// Edit the picture in the comment-art below, or regenerate with a new grid.

constexpr int CAT_W = 32;
constexpr int CAT_H = 40;

// RGB565 colors
const uint16_t CAT_PALETTE[] = {
  0x0000,  // 0 . transparent
  0x5162,  // 1 K outline rgb(80, 45, 20)
  0xED0A,  // 2 O orange fur rgb(236, 160, 80)
  0xCB85,  // 3 D dark stripe rgb(200, 115, 45)
  0xFEF5,  // 4 L cream paws rgb(252, 222, 175)
  0xFFDE,  // 5 W white chest/muzzle rgb(255, 250, 240)
  0xF4B4,  // 6 P pink ears/nose rgb(240, 150, 165)
  0x1882,  // 7 E eye rgb(25, 18, 18)
  0xFFFF,  // 8 H eye shine rgb(255, 255, 255)
};

const uint8_t CAT_PIXELS[CAT_H][CAT_W] = {
  {0,0,0,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,0,0,0},  // ...K........................K...
  {0,0,0,1,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,1,0,0,0},  // ...KK......................KK...
  {0,0,1,6,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,6,1,0,0},  // ..KPOK....................KOPK..
  {0,0,1,6,6,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,6,6,1,0,0},  // ..KPPOK..................KOPPK..
  {0,0,1,6,6,6,2,1,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,1,2,6,6,6,1,0,0},  // ..KPPPOK................KOPPPK..
  {0,0,1,6,6,6,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,2,2,6,6,6,1,0,0},  // ..KPPPOOKKKKKKKKKKKKKKKKOOPPPK..
  {0,1,6,6,6,6,2,2,3,3,2,2,2,2,2,2,2,2,2,2,2,2,3,3,2,2,6,6,6,6,1,0},  // .KPPPPOODDOOOOOOOOOOOODDOOPPPPK.
  {0,1,6,6,6,2,2,2,2,2,3,2,2,3,2,2,2,2,3,2,2,3,2,2,2,2,2,6,6,6,1,0},  // .KPPPOOOOODOODOOOODOODOOOOOPPPK.
  {0,1,2,2,2,2,2,2,2,2,2,3,2,2,3,2,2,3,2,2,3,2,2,2,2,2,2,2,2,2,1,0},  // .KOOOOOOOOODOODOODOODOOOOOOOOOK.
  {0,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,0},  // .KOOOOOOOOOOOOOOOOOOOOOOOOOOOOK.
  {1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1},  // KOOOOOOOOOOOOOOOOOOOOOOOOOOOOOOK
  {1,2,2,2,2,2,2,7,7,7,2,2,2,2,2,2,2,2,2,2,2,2,7,7,7,2,2,2,2,2,2,1},  // KOOOOOOEEEOOOOOOOOOOOOEEEOOOOOOK
  {1,2,2,2,2,2,7,7,7,7,7,2,2,2,2,2,2,2,2,2,2,7,7,7,7,7,2,2,2,2,2,1},  // KOOOOOEEEEEOOOOOOOOOOEEEEEOOOOOK
  {1,2,2,2,2,2,7,8,7,7,7,2,2,2,2,2,2,2,2,2,2,7,8,7,7,7,2,2,2,2,2,1},  // KOOOOOEHEEEOOOOOOOOOOEHEEEOOOOOK
  {1,2,2,2,2,2,7,7,7,7,7,2,2,2,2,2,2,2,2,2,2,7,7,7,7,7,2,2,2,2,2,1},  // KOOOOOEEEEEOOOOOOOOOOEEEEEOOOOOK
  {1,3,2,2,2,2,2,7,7,7,2,2,2,2,2,2,2,2,2,2,2,2,7,7,7,2,2,2,2,2,3,1},  // KDOOOOOEEEOOOOOOOOOOOOEEEOOOOODK
  {1,2,2,2,2,2,2,2,2,2,2,2,2,5,6,6,6,6,5,2,2,2,2,2,2,2,2,2,2,2,2,1},  // KOOOOOOOOOOOOWPPPPWOOOOOOOOOOOOK
  {0,1,3,2,2,2,2,2,2,2,2,5,5,5,5,6,6,5,5,5,5,2,2,2,2,2,2,2,2,3,1,0},  // .KDOOOOOOOOWWWWPPWWWWOOOOOOOODK.
  {0,1,2,2,2,2,2,2,2,2,5,5,5,5,5,1,1,5,5,5,5,5,2,2,2,2,2,2,2,2,1,0},  // .KOOOOOOOOWWWWWKKWWWWWOOOOOOOOK.
  {0,0,1,2,2,2,2,2,2,2,5,5,5,5,1,5,5,1,5,5,5,5,2,2,2,2,2,2,2,1,0,0},  // ..KOOOOOOOWWWWKWWKWWWWOOOOOOOK..
  {0,0,1,2,2,2,2,2,2,2,2,5,5,5,5,5,5,5,5,5,5,2,2,2,2,2,2,2,2,1,0,0},  // ..KOOOOOOOOWWWWWWWWWWOOOOOOOOK..
  {0,0,0,1,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,1,0,0,0},  // ...KKOOOOOOOOOOOOOOOOOOOOOOKK...
  {0,0,0,0,0,1,2,2,2,2,3,2,2,2,2,2,2,2,2,2,2,3,2,2,2,2,1,0,0,0,0,0},  // .....KOOOODOOOOOOOOOODOOOOK.....
  {0,0,0,0,0,1,2,2,2,2,2,2,2,5,5,5,5,5,5,2,2,2,2,2,2,2,1,0,0,0,0,0},  // .....KOOOOOOOWWWWWWOOOOOOOK.....
  {0,0,0,0,0,1,2,3,2,2,2,2,5,5,5,5,5,5,5,5,2,2,2,2,3,2,1,0,0,0,0,0},  // .....KODOOOOWWWWWWWWOOOODOK.....
  {0,0,0,0,0,1,2,2,2,2,2,5,5,5,5,5,5,5,5,5,5,2,2,2,2,2,1,0,0,0,0,0},  // .....KOOOOOWWWWWWWWWWOOOOOK.....
  {0,0,0,0,0,1,2,3,2,2,1,5,5,5,5,5,5,5,5,5,5,1,2,2,3,2,1,0,0,0,0,0},  // .....KODOOKWWWWWWWWWWKOODOK.....
  {0,0,0,0,0,1,2,2,2,2,1,5,5,5,5,5,5,5,5,5,5,1,2,2,2,2,1,0,0,0,0,0},  // .....KOOOOKWWWWWWWWWWKOOOOK.....
  {0,0,0,0,0,1,2,3,2,2,1,5,5,5,5,5,5,5,5,5,5,1,2,2,3,2,1,0,0,0,0,0},  // .....KODOOKWWWWWWWWWWKOODOK.....
  {0,0,0,0,1,4,4,4,4,4,1,5,5,5,5,5,5,5,5,5,5,1,4,4,4,4,4,1,0,0,0,0},  // ....KLLLLLKWWWWWWWWWWKLLLLLK....
  {0,0,0,0,1,4,4,4,4,4,1,5,5,5,5,5,5,5,5,5,5,1,4,4,4,4,4,1,0,0,0,0},  // ....KLLLLLKWWWWWWWWWWKLLLLLK....
  {0,0,0,0,0,1,1,1,1,1,2,5,5,5,5,5,5,5,5,5,5,2,1,1,1,1,1,0,0,0,0,0},  // .....KKKKKOWWWWWWWWWWOKKKKK.....
  {0,0,0,0,0,1,2,2,2,2,2,5,5,5,5,5,5,5,5,5,5,2,2,2,2,2,1,0,0,0,0,0},  // .....KOOOOOWWWWWWWWWWOOOOOK.....
  {0,0,0,0,0,1,2,2,2,2,2,2,5,5,5,5,5,5,5,5,2,2,2,2,2,2,1,0,0,0,0,0},  // .....KOOOOOOWWWWWWWWOOOOOOK.....
  {0,0,0,0,0,0,1,2,2,2,2,2,2,5,5,5,5,5,5,2,2,2,2,2,2,1,0,0,0,0,0,0},  // ......KOOOOOOWWWWWWOOOOOOK......
  {0,0,0,0,0,0,1,2,2,2,2,2,2,2,2,5,5,2,2,2,2,2,2,2,2,1,0,0,0,0,0,0},  // ......KOOOOOOOOWWOOOOOOOOK......
  {0,0,0,0,0,0,0,1,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,0,0,0,0,0,0,0},  // .......KOOOOOOOOOOOOOOOOK.......
  {0,0,0,0,0,0,1,4,4,4,4,4,4,1,2,2,2,2,1,4,4,4,4,4,4,1,0,0,0,0,0,0},  // ......KLLLLLLKOOOOKLLLLLLK......
  {0,0,0,0,0,0,1,4,4,4,4,4,4,1,1,1,1,1,1,4,4,4,4,4,4,1,0,0,0,0,0,0},  // ......KLLLLLLKKKKKKLLLLLLK......
  {0,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,0,0},  // .......KKKKKK......KKKKKK.......
};

// The corner between the open mouth's 4 middle pixels (FACE_MOUTH_OPEN): a scene's Mouth anchor
constexpr int CAT_MOUTH_X = 16;
constexpr int CAT_MOUTH_Y = 20;

// The adult and Elder forms recolor CAT_PIXELS, index for index. Baby, Child and Teen keep
// CAT_PALETTE and grow by their drawing scale instead.

const uint16_t GOLDEN_PALETTE[] = {  // Golden adult: few care mistakes
  0x0000,  // 0 transparent
  0x6A21,  // 1 outline rgb(110, 70, 10)
  0xFE47,  // 2 fur rgb(250, 200, 60)
  0xE4A3,  // 3 stripe rgb(225, 150, 30)
  0xFF55,  // 4 paws rgb(255, 235, 170)
  0xFFDD,  // 5 chest and muzzle rgb(255, 250, 235)
  0xF4B4,  // 6 ears and nose rgb(240, 150, 165)
  0x1882,  // 7 eye rgb(25, 18, 18)
  0xFFFF,  // 8 eye shine rgb(255, 255, 255)
};

const uint16_t TABBY_PALETTE[] = {  // Tabby adult: some
  0x0000,  // 0 transparent
  0x3186,  // 1 outline rgb(50, 50, 55)
  0x94B4,  // 2 fur rgb(150, 150, 160)
  0x5AED,  // 3 stripe rgb(95, 95, 105)
  0xD6BB,  // 4 paws rgb(215, 215, 220)
  0xF79E,  // 5 chest and muzzle rgb(240, 240, 240)
  0xE4B4,  // 6 ears and nose rgb(230, 150, 160)
  0x1882,  // 7 eye rgb(25, 18, 18)
  0xFFFF,  // 8 eye shine rgb(255, 255, 255)
};

const uint16_t SCRUFFY_PALETTE[] = {  // Scruffy adult: many
  0x0000,  // 0 transparent
  0x28E2,  // 1 outline rgb(40, 30, 20)
  0x7AE8,  // 2 fur rgb(120, 95, 70)
  0x51E5,  // 3 stripe rgb(80, 60, 40)
  0x940C,  // 4 paws rgb(150, 130, 100)
  0xAD11,  // 5 chest and muzzle rgb(170, 160, 140)
  0xAB6D,  // 6 ears and nose rgb(170, 110, 110)
  0x1882,  // 7 eye rgb(25, 18, 18)
  0xCE59,  // 8 eye shine rgb(200, 200, 200)
};

const uint16_t ELDER_PALETTE[] = {  // Elder: silver
  0x0000,  // 0 transparent
  0x5ACC,  // 1 outline rgb(90, 90, 100)
  0xDEFC,  // 2 fur rgb(220, 220, 225)
  0xBDD8,  // 3 stripe rgb(185, 185, 195)
  0xF79E,  // 4 paws rgb(240, 240, 240)
  0xFFDF,  // 5 chest and muzzle rgb(250, 250, 250)
  0xE556,  // 6 ears and nose rgb(230, 170, 180)
  0x2946,  // 7 eye rgb(40, 40, 50)
  0xFFFF,  // 8 eye shine rgb(255, 255, 255)
};

// The Egg, 16 x 20, drawn x4. Same format as the kitten, with its own palette.

constexpr int EGG_W = 16;
constexpr int EGG_H = 20;

const uint16_t EGG_PALETTE[] = {
  0x0000,  // 0 . transparent
  0x5162,  // 1 K outline rgb(80, 45, 20)
  0xFF9A,  // 2 S shell rgb(250, 240, 215)
  0xED0A,  // 3 O spot, the kitten's fur rgb(236, 160, 80)
  0xDE54,  // 4 D shade rgb(220, 200, 165)
};

const uint8_t EGG_PIXELS[EGG_H][EGG_W] = {
  {0,0,0,0,0,0,1,1,1,1,0,0,0,0,0,0},  // ......KKKK......
  {0,0,0,0,1,1,2,2,2,2,1,1,0,0,0,0},  // ....KKSSSSKK....
  {0,0,0,1,2,2,2,2,2,2,2,2,1,0,0,0},  // ...KSSSSSSSSK...
  {0,0,1,2,2,2,3,3,2,2,2,2,2,1,0,0},  // ..KSSSOOSSSSSK..
  {0,0,1,2,2,3,3,3,3,2,2,2,2,1,0,0},  // ..KSSOOOOSSSSK..
  {0,1,2,2,2,2,3,3,2,2,2,2,2,2,1,0},  // .KSSSSOOSSSSSSK.
  {0,1,2,2,2,2,2,2,2,2,2,3,3,2,1,0},  // .KSSSSSSSSSOOSK.
  {0,1,2,2,2,2,2,2,2,2,3,3,3,3,1,0},  // .KSSSSSSSSOOOOK.
  {1,2,2,2,2,2,2,2,2,2,2,3,3,2,2,1},  // KSSSSSSSSSSOOSSK
  {1,2,2,3,3,2,2,2,2,2,2,2,2,2,2,1},  // KSSOOSSSSSSSSSSK
  {1,2,3,3,3,3,2,2,2,2,2,2,2,2,2,1},  // KSOOOOSSSSSSSSSK
  {1,2,2,3,3,2,2,2,2,2,3,3,2,2,2,1},  // KSSOOSSSSSOOSSSK
  {1,2,2,2,2,2,2,2,2,3,3,3,3,2,2,1},  // KSSSSSSSSOOOOSSK
  {1,4,2,2,2,2,2,2,2,2,3,3,2,2,4,1},  // KDSSSSSSSSOOSSDK
  {1,4,2,2,2,2,2,2,2,2,2,2,2,2,4,1},  // KDSSSSSSSSSSSSDK
  {0,1,4,2,2,2,2,2,2,2,2,2,2,4,1,0},  // .KDSSSSSSSSSSDK.
  {0,1,4,4,2,2,2,2,2,2,2,2,4,4,1,0},  // .KDDSSSSSSSSDDK.
  {0,0,1,4,4,4,2,2,2,2,4,4,4,1,0,0},  // ..KDDDSSSSDDDK..
  {0,0,0,1,1,4,4,4,4,4,4,1,1,0,0,0},  // ...KKDDDDDDKK...
  {0,0,0,0,0,1,1,1,1,1,1,0,0,0,0,0},  // .....KKKKKK.....
};

// 10 x 10 icons, drawn x2: the action bar, the pet's need cues, and its poops.
// Same format as the kitten: each pixel is an index into ICON_PALETTE, 0 = transparent.

constexpr int ICON_SIZE = 10;

const uint16_t ICON_PALETTE[] = {
  0x0000,  // 0 . transparent
  0xFFDE,  // 1 W white rgb(255, 250, 240)
  0x2A26,  // 2 K nori rgb(40, 70, 50)
  0xCF28,  // 3 G ball rgb(200, 230, 70)
  0xFE87,  // 4 Y sponge rgb(250, 210, 60)
  0xCCA3,  // 5 y sponge hole rgb(200, 150, 30)
  0x969F,  // 6 B bubble rgb(150, 210, 255)
  0xBDFF,  // 7 Z sleep z rgb(190, 190, 255)
  0xF32B,  // 8 R red bar rgb(240, 100, 90)
  0x5E8F,  // 9 g green bar rgb(90, 210, 120)
  0x5D1F,  // 10 b blue bar rgb(90, 160, 250)
  0x8AA5,  // 11 P poop rgb(140, 85, 40)
  0x59A3,  // 12 p poop shadow rgb(95, 55, 25)
};

const uint8_t ICON_FEED[ICON_SIZE][ICON_SIZE] = {
  {0,0,0,0,1,1,0,0,0,0},  // ....WW....
  {0,0,0,1,1,1,1,0,0,0},  // ...WWWW...
  {0,0,1,1,1,1,1,1,0,0},  // ..WWWWWW..
  {0,0,1,1,1,1,1,1,0,0},  // ..WWWWWW..
  {0,1,1,1,1,1,1,1,1,0},  // .WWWWWWWW.
  {0,1,1,1,1,1,1,1,1,0},  // .WWWWWWWW.
  {1,1,1,2,2,2,2,1,1,1},  // WWWKKKKWWW
  {1,1,1,2,2,2,2,1,1,1},  // WWWKKKKWWW
  {1,1,1,2,2,2,2,1,1,1},  // WWWKKKKWWW
  {0,1,1,2,2,2,2,1,1,0},  // .WWKKKKWW.
};

const uint8_t ICON_PLAY[ICON_SIZE][ICON_SIZE] = {
  {0,0,0,3,3,3,3,0,0,0},  // ...GGGG...
  {0,3,3,3,3,3,3,3,3,0},  // .GGGGGGGG.
  {0,3,3,3,3,3,3,3,3,0},  // .GGGGGGGG.
  {1,3,3,3,3,3,3,3,3,1},  // WGGGGGGGGW
  {3,1,3,3,3,3,3,3,1,3},  // GWGGGGGGWG
  {3,3,1,1,3,3,1,1,3,3},  // GGWWGGWWGG
  {3,3,3,3,1,1,3,3,3,3},  // GGGGWWGGGG
  {0,3,3,3,3,3,3,3,3,0},  // .GGGGGGGG.
  {0,3,3,3,3,3,3,3,3,0},  // .GGGGGGGG.
  {0,0,0,3,3,3,3,0,0,0},  // ...GGGG...
};

const uint8_t ICON_CLEAN[ICON_SIZE][ICON_SIZE] = {
  {0,0,0,0,0,0,6,6,0,0},  // ......BB..
  {0,0,0,0,0,6,0,0,6,0},  // .....B..B.
  {0,6,6,0,0,6,0,0,6,0},  // .BB..B..B.
  {6,0,0,6,0,0,6,6,0,0},  // B..B..BB..
  {6,0,0,6,0,0,0,0,0,0},  // B..B......
  {0,6,6,0,0,0,0,0,0,0},  // .BB.......
  {4,4,4,4,4,4,4,4,4,4},  // YYYYYYYYYY
  {4,5,4,4,4,5,4,4,5,4},  // YyYYYyYYyY
  {4,4,4,5,4,4,4,5,4,4},  // YYYyYYYyYY
  {4,4,4,4,4,4,4,4,4,4},  // YYYYYYYYYY
};

const uint8_t ICON_SLEEP[ICON_SIZE][ICON_SIZE] = {
  {7,7,7,7,7,0,0,0,0,0},  // ZZZZZ.....
  {0,0,0,7,0,0,0,0,0,0},  // ...Z......
  {0,0,7,0,0,0,0,0,0,0},  // ..Z.......
  {0,7,0,0,0,0,0,0,0,0},  // .Z........
  {7,7,7,7,7,0,0,0,0,0},  // ZZZZZ.....
  {0,0,0,0,0,0,0,0,0,0},  // ..........
  {0,0,0,0,0,0,7,7,7,7},  // ......ZZZZ
  {0,0,0,0,0,0,0,0,7,0},  // ........Z.
  {0,0,0,0,0,0,0,7,0,0},  // .......Z..
  {0,0,0,0,0,0,7,7,7,7},  // ......ZZZZ
};

const uint8_t ICON_STATS[ICON_SIZE][ICON_SIZE] = {
  {0,0,0,0,0,0,0,10,10,0},  // .......bb.
  {0,0,0,0,0,0,0,10,10,0},  // .......bb.
  {0,0,0,0,0,0,0,10,10,0},  // .......bb.
  {0,0,0,0,9,9,0,10,10,0},  // ....gg.bb.
  {0,0,0,0,9,9,0,10,10,0},  // ....gg.bb.
  {0,0,0,0,9,9,0,10,10,0},  // ....gg.bb.
  {0,8,8,0,9,9,0,10,10,0},  // .RR.gg.bb.
  {0,8,8,0,9,9,0,10,10,0},  // .RR.gg.bb.
  {0,8,8,0,9,9,0,10,10,0},  // .RR.gg.bb.
  {1,1,1,1,1,1,1,1,1,1},  // WWWWWWWWWW
};

const uint8_t ICON_MEDICINE[ICON_SIZE][ICON_SIZE] = {
  {0,1,1,1,1,1,1,1,1,0},  // .WWWWWWWW.
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {1,8,8,8,8,8,8,8,8,1},  // WRRRRRRRRW
  {1,8,8,8,8,8,8,8,8,1},  // WRRRRRRRRW
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {1,1,1,1,8,8,1,1,1,1},  // WWWWRRWWWW
  {0,1,1,1,1,1,1,1,1,0},  // .WWWWWWWW.
};

const uint8_t ICON_POOP[ICON_SIZE][ICON_SIZE] = {
  {0,0,0,0,11,11,0,0,0,0},       // ....PP....
  {0,0,0,11,11,11,0,0,0,0},      // ...PPP....
  {0,0,11,11,11,11,11,11,0,0},   // ..PPPPPP..
  {0,0,12,12,12,12,12,12,0,0},   // ..pppppp..
  {0,11,11,11,11,11,11,11,11,0}, // .PPPPPPPP.
  {0,11,11,11,11,11,11,11,11,0}, // .PPPPPPPP.
  {0,12,12,12,12,12,12,12,12,0}, // .pppppppp.
  {11,11,11,11,11,11,11,11,11,11},  // PPPPPPPPPP
  {11,11,11,11,11,11,11,11,11,11},  // PPPPPPPPPP
  {0,11,11,11,11,11,11,11,11,0}, // .PPPPPPPP.
};

// A voice message (15b): a speech bubble with a sound wave in it. It waits on the pet screen while
// she hasn't listened, and it is the bar's Listen.
const uint8_t ICON_VOICE[ICON_SIZE][ICON_SIZE] = {
  {0,1,1,1,1,1,1,1,1,0},  // .WWWWWWWW.
  {1,6,6,6,6,6,6,6,6,1},  // WBBBBBBBBW
  {1,6,6,6,2,6,6,6,6,1},  // WBBBKBBBBW
  {1,6,2,6,2,6,2,6,6,1},  // WBKBKBKBBW
  {1,6,2,6,2,6,2,6,2,1},  // WBKBKBKBKW
  {1,6,2,6,2,6,2,6,6,1},  // WBKBKBKBBW
  {1,6,6,6,2,6,6,6,6,1},  // WBBBKBBBBW
  {0,1,6,1,1,1,1,1,1,0},  // .WBWWWWWW.
  {0,1,6,1,0,0,0,0,0,0},  // .WBW......
  {0,1,1,0,0,0,0,0,0,0},  // .WW.......
};

// Scene props, drawn x3 centered on their point: the same format, with PROP_PALETTE.
// The fish's blue, and each key color below it, is in no other palette, so a screenshot can find
// the prop by its color. Each key color's box is centered on its sprite.

constexpr int PROP_SCALE = 3;

const uint16_t PROP_PALETTE[] = {
  0x0000,  // 0 . transparent
  0x28E3,  // 1 K outline rgb(40, 30, 30)
  0x447B,  // 2 B fish blue rgb(70, 140, 220)
  0xBF1F,  // 3 L fish belly rgb(190, 225, 250)
  0x2AD5,  // 4 D fish tail rgb(40, 90, 170)
  0xF7BD,  // 5 W bone rgb(245, 245, 235)
  0xFB72,  // 6 H heart rgb(250, 110, 150)
  0xCC68,  // 7 C cookie rgb(205, 140, 70)
  0x5983,  // 8 c chocolate chip rgb(90, 50, 30)
  0xE146,  // 9 R ball red rgb(230, 40, 50), key color
  0xFF27,  // 10 Y sparkle and sunray rgb(255, 230, 60)
  0xAF1F,  // 11 U bubble rgb(170, 225, 255)
  0xF645,  // 12 S sponge rgb(245, 200, 40), key color
  0xBC62,  // 13 s sponge hole rgb(190, 140, 20)
  0xF754,  // 14 M moon rgb(245, 235, 160), key color
  0xCE5F,  // 15 Z sleep z rgb(200, 200, 255)
  0xFD43,  // 16 O sun rgb(255, 170, 30), key color
  0xEA8F,  // 17 P pill rgb(235, 80, 120), key color
  0x3E4B,  // 18 G green plus rgb(60, 200, 90)
  0xD8E3,  // 19 X red cross rgb(220, 30, 30), key color
};

const uint8_t PROP_FISH[7][13] = {
  {0,0,0,1,1,1,1,1,1,0,0,0,1},  // ...KKKKKK...K
  {0,0,1,2,2,2,2,2,2,1,0,1,1},  // ..KBBBBBBK.KK
  {0,1,2,1,2,2,2,2,2,2,1,4,1},  // .KBKBBBBBBKDK
  {1,2,2,2,2,2,2,2,2,2,2,2,1},  // KBBBBBBBBBBBK
  {0,1,2,3,3,3,3,3,3,2,1,4,1},  // .KBLLLLLLBKDK
  {0,0,1,2,3,3,3,3,2,1,0,1,1},  // ..KBLLLLBK.KK
  {0,0,0,1,1,1,1,1,1,0,0,0,1},  // ...KKKKKK...K
};

const uint8_t PROP_FISH_BITTEN[7][9] = {
  {0,0,1,1,1,0,0,0,1},  // ..KKK...K
  {0,1,2,2,2,1,0,1,1},  // .KBBBK.KK
  {1,2,2,2,2,2,1,4,1},  // KBBBBBKDK
  {0,1,2,2,2,2,2,2,1},  // .KBBBBBBK
  {1,2,3,3,3,2,1,4,1},  // KBLLLBKDK
  {0,1,2,3,2,1,0,1,1},  // .KBLBK.KK
  {0,0,1,1,1,0,0,0,1},  // ..KKK...K
};

const uint8_t PROP_BONES[3][13] = {
  {5,5,0,0,0,5,0,5,0,5,0,0,5},  // WW...W.W.W..W
  {5,5,5,5,5,5,5,5,5,5,5,5,5},  // WWWWWWWWWWWWW
  {5,5,0,0,0,5,0,5,0,5,0,0,5},  // WW...W.W.W..W
};

const uint8_t PROP_HEART[7][7] = {
  {0,6,6,0,6,6,0},  // .HH.HH.
  {6,5,6,6,6,6,6},  // HWHHHHH
  {6,6,6,6,6,6,6},  // HHHHHHH
  {6,6,6,6,6,6,6},  // HHHHHHH
  {0,6,6,6,6,6,0},  // .HHHHH.
  {0,0,6,6,6,0,0},  // ..HHH..
  {0,0,0,6,0,0,0},  // ...H...
};

const uint8_t PROP_COOKIE[7][7] = {
  {0,1,1,1,1,1,0},  // .KKKKK.
  {1,7,7,8,7,7,1},  // KCCcCCK
  {1,7,8,7,7,7,1},  // KCcCCCK
  {1,7,7,7,8,7,1},  // KCCCcCK
  {1,8,7,7,7,7,1},  // KcCCCCK
  {1,7,7,8,7,7,1},  // KCCcCCK
  {0,1,1,1,1,1,0},  // .KKKKK.
};

const uint8_t PROP_BALL[7][7] = {
  {0,0,1,1,1,0,0},  // ..KKK..
  {0,1,9,9,5,1,0},  // .KRRWK.
  {1,9,9,5,5,9,1},  // KRRWWRK
  {1,9,5,5,9,9,1},  // KRWWRRK
  {1,5,5,9,9,9,1},  // KWWRRRK
  {0,1,9,9,9,1,0},  // .KRRRK.
  {0,0,1,1,1,0,0},  // ..KKK..
};

const uint8_t PROP_SPARKLE[5][5] = {
  {0,0,10,0,0},     // ..Y..
  {0,0,10,0,0},     // ..Y..
  {10,10,5,10,10},  // YYWYY
  {0,0,10,0,0},     // ..Y..
  {0,0,10,0,0},     // ..Y..
};

const uint8_t PROP_BUBBLE[5][5] = {
  {0,11,11,11,0},  // .UUU.
  {11,5,0,0,11},   // UW..U
  {11,0,0,0,11},   // U...U
  {11,0,0,0,11},   // U...U
  {0,11,11,11,0},  // .UUU.
};

const uint8_t PROP_SPONGE[7][11] = {
  {1,1,1,1,1,1,1,1,1,1,1},             // KKKKKKKKKKK
  {1,12,12,12,12,12,12,12,12,12,1},    // KSSSSSSSSSK
  {1,12,13,12,12,12,12,13,12,12,1},    // KSsSSSSsSSK
  {1,12,12,12,13,12,12,12,12,12,1},    // KSSSsSSSSSK
  {1,12,13,12,12,12,12,12,13,12,1},    // KSsSSSSSsSK
  {1,12,12,12,12,12,12,12,12,12,1},    // KSSSSSSSSSK
  {1,1,1,1,1,1,1,1,1,1,1},             // KKKKKKKKKKK
};

const uint8_t PROP_MOON[7][7] = {
  {0,0,1,1,1,0,0},     // ..KKK..
  {0,1,14,14,14,1,0},  // .KMMMK.
  {1,14,14,1,1,0,0},   // KMMKK..
  {1,14,1,0,0,0,0},    // KMK....
  {1,14,14,1,1,0,0},   // KMMKK..
  {0,1,14,14,14,1,0},  // .KMMMK.
  {0,0,1,1,1,0,0},     // ..KKK..
};

const uint8_t PROP_ZZ[7][7] = {
  {15,15,15,15,0,0,0},  // ZZZZ...
  {0,0,15,0,0,0,0},     // ..Z....
  {0,15,0,0,0,0,0},     // .Z.....
  {15,15,15,15,0,0,0},  // ZZZZ...
  {0,0,0,0,15,15,15},   // ....ZZZ
  {0,0,0,0,0,15,0},     // .....Z.
  {0,0,0,0,15,15,15},   // ....ZZZ
};

const uint8_t PROP_SUN[7][7] = {
  {10,0,0,10,0,0,10},     // Y..Y..Y
  {0,0,16,16,16,0,0},     // ..OOO..
  {0,16,16,16,16,16,0},   // .OOOOO.
  {10,16,16,16,16,16,10}, // YOOOOOY
  {0,16,16,16,16,16,0},   // .OOOOO.
  {0,0,16,16,16,0,0},     // ..OOO..
  {10,0,0,10,0,0,10},     // Y..Y..Y
};

const uint8_t PROP_PILL[5][7] = {
  {0,1,1,1,1,1,0},        // .KKKKK.
  {1,5,17,17,17,17,1},    // KWPPPPK
  {1,17,17,17,17,17,1},   // KPPPPPK
  {1,17,17,17,17,17,1},   // KPPPPPK
  {0,1,1,1,1,1,0},        // .KKKKK.
};

const uint8_t PROP_PLUS[5][5] = {
  {0,0,18,0,0},       // ..G..
  {0,0,18,0,0},       // ..G..
  {18,18,18,18,18},   // GGGGG
  {0,0,18,0,0},       // ..G..
  {0,0,18,0,0},       // ..G..
};

const uint8_t PROP_CROSS[7][7] = {
  {19,19,0,0,0,19,19},     // XX...XX
  {19,19,19,0,19,19,19},   // XXX.XXX
  {0,19,19,19,19,19,0},    // .XXXXX.
  {0,0,19,19,19,0,0},      // ..XXX..
  {0,19,19,19,19,19,0},    // .XXXXX.
  {19,19,19,0,19,19,19},   // XXX.XXX
  {19,19,0,0,0,19,19},     // XX...XX
};

struct PropSprite { const uint8_t* pixels; uint8_t w, h; };

template <int H, int W>
constexpr PropSprite propSprite(const uint8_t (&pixels)[H][W]) { return {&pixels[0][0], W, H}; }

constexpr PropSprite PROP_SPRITES[] = {  // in Prop order
  propSprite(PROP_FISH), propSprite(PROP_FISH_BITTEN), propSprite(PROP_BONES), propSprite(PROP_HEART),
  propSprite(PROP_COOKIE), propSprite(PROP_BALL), propSprite(PROP_SPARKLE), propSprite(PROP_BUBBLE),
  propSprite(PROP_SPONGE), propSprite(PROP_MOON), propSprite(PROP_ZZ), propSprite(PROP_SUN),
  propSprite(PROP_PILL), propSprite(PROP_PLUS), propSprite(PROP_CROSS)};
static_assert(std::size(PROP_SPRITES) == static_cast<int>(Prop::Cross) + 1, "one sprite per Prop");

// The kitten's faces: the pixels each one changes in CAT_PIXELS, drawn over it with the form's palette.

struct FacePixel { uint8_t x, y, index; };

const FacePixel FACE_MOUTH_OPEN[] = {
  {15, 19, 1}, {16, 19, 1},                            // KKKK  columns 14-17
  {14, 20, 1}, {15, 20, 6}, {16, 20, 6}, {17, 20, 1},  // KPPK
  {15, 21, 1}, {16, 21, 1},                            // .KK.
};

const FacePixel FACE_HAPPY[] = {  // both eyes shut in a smile: the left eye, then the right
  {7, 11, 2}, {8, 11, 2}, {9, 11, 2},                               // .OOO.
  {6, 12, 2}, {7, 12, 1}, {8, 12, 1}, {9, 12, 1}, {10, 12, 2},      // OKKKO
  {6, 13, 1}, {7, 13, 2}, {8, 13, 2}, {9, 13, 2}, {10, 13, 1},      // KOOOK
  {6, 14, 2}, {7, 14, 2}, {8, 14, 2}, {9, 14, 2}, {10, 14, 2},      // OOOOO
  {7, 15, 2}, {8, 15, 2}, {9, 15, 2},                               // .OOO.
  {22, 11, 2}, {23, 11, 2}, {24, 11, 2},                            // .OOO.
  {21, 12, 2}, {22, 12, 1}, {23, 12, 1}, {24, 12, 1}, {25, 12, 2},  // OKKKO
  {21, 13, 1}, {22, 13, 2}, {23, 13, 2}, {24, 13, 2}, {25, 13, 1},  // KOOOK
  {21, 14, 2}, {22, 14, 2}, {23, 14, 2}, {24, 14, 2}, {25, 14, 2},  // OOOOO
  {22, 15, 2}, {23, 15, 2}, {24, 15, 2},                            // .OOO.
};

const FacePixel FACE_SOUR[] = {  // both eyes squeezed shut, > <: the left eye, then the right
  {7, 11, 1}, {8, 11, 2}, {9, 11, 2},                               // .KOO.
  {6, 12, 2}, {7, 12, 2}, {8, 12, 1}, {9, 12, 2}, {10, 12, 2},      // OOKOO
  {6, 13, 2}, {7, 13, 2}, {8, 13, 2}, {9, 13, 1}, {10, 13, 2},      // OOOKO
  {6, 14, 2}, {7, 14, 2}, {8, 14, 1}, {9, 14, 2}, {10, 14, 2},      // OOKOO
  {7, 15, 1}, {8, 15, 2}, {9, 15, 2},                               // .KOO.
  {22, 11, 2}, {23, 11, 2}, {24, 11, 1},                            // .OOK.
  {21, 12, 2}, {22, 12, 2}, {23, 12, 1}, {24, 12, 2}, {25, 12, 2},  // OOKOO
  {21, 13, 2}, {22, 13, 1}, {23, 13, 2}, {24, 13, 2}, {25, 13, 2},  // OKOOO
  {21, 14, 2}, {22, 14, 2}, {23, 14, 1}, {24, 14, 2}, {25, 14, 2},  // OOKOO
  {22, 15, 2}, {23, 15, 2}, {24, 15, 1},                            // .OOK.
};

struct FaceSprite { const FacePixel* pixels; uint8_t n; };

// Shut lists no pixels: pet_screen draws it as the blink's closed eyes.
constexpr FaceSprite FACES[] = {  // in Face order
  {nullptr, 0}, {FACE_MOUTH_OPEN, std::size(FACE_MOUTH_OPEN)}, {FACE_HAPPY, std::size(FACE_HAPPY)},
  {FACE_SOUR, std::size(FACE_SOUR)}, {nullptr, 0}};
static_assert(std::size(FACES) == static_cast<int>(Face::Shut) + 1, "one face per Face");
