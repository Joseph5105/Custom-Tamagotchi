#pragma once
#include <stdint.h>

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

// The adult, Elder and Gone forms recolor CAT_PIXELS, index for index. Baby, Child and Teen keep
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

const uint16_t GHOST_PALETTE[] = {  // Gone: a pale ghost, drawn with its eyes shut
  0x0000,  // 0 transparent
  0x6C17,  // 1 outline rgb(110, 130, 190)
  0xCEFF,  // 2 fur rgb(205, 220, 250)
  0xBE5E,  // 3 stripe rgb(185, 200, 240)
  0xDF5F,  // 4 paws rgb(220, 232, 255)
  0xEF9F,  // 5 chest and muzzle rgb(235, 242, 255)
  0xCE9F,  // 6 ears and nose rgb(200, 210, 250)
  0x5B32,  // 7 eye rgb(90, 100, 150)
  0xEF9F,  // 8 eye shine rgb(235, 242, 255)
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
