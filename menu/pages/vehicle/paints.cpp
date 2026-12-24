#include "vehicle/paints.hpp"

using ol::PartSlot;

const PartSlot paintLayers[PaintColour::layers] = {
    PartSlot{0xfdb508cb}, PartSlot{0x96853611}, PartSlot{0x5a3d8325},
    PartSlot{0xace68306}, PartSlot{0x7f520968}, PartSlot{0x5271c29},
};
const PartSlot finishLayers[PaintFinish::layers] = {PartSlot{0xc22b0bd3}, PartSlot{0x1fd596cb}, PartSlot{0xdd9e4400}};

namespace {

constexpr PaintColour colours[] = {
    {.name = "Red", .parts = {0x28fca27b, 0x7f7b63bb, 0x1207b54a, 0x846cae06, 0x287c4416, 0xcfe696c5}},
    {.name = "Orange", .parts = {0x79b22037, 0xfaa46813, 0x6f3318e6, 0xec303b62, 0x16bffa1c, 0xab597d7d}},
    {.name = "Yellow", .parts = {0x7d045893, 0x9194bd4b, 0xdee184d4, 0x481d6046, 0xd80553ee, 0x1bd462d}},
    {.name = "Lime", .parts = {0x2d25e1b9, 0x2a66bb19, 0xfb481c27, 0x3ffc14c0, 0xf55604c5, 0xa4f27d18}},
    {.name = "Green", .parts = {0x830cdbd4, 0xabb93093, 0x2d20c308, 0x9a0f57c, 0x28b08b44, 0xe813d5b0}},
    {.name = "Turquoise", .parts = {0xcaca54a9, 0x1ba21fee, 0xbd148b8, 0x16da363c, 0x9f19eb3f, 0xe58e847d}},
    {.name = "Cyan", .parts = {0x2d25cf76, 0x2639585a, 0x9d590c01, 0xf9f4578, 0x53c8d0a3, 0xcfbbfc00}},
    {.name = "Sky blue", .parts = {0x4ffaa0c6, 0xde5f4daf, 0x948e42fb, 0xcc3d49aa, 0x7f64d624, 0x23929c55}},
    {.name = "Blue", .parts = {0xc96a60a8, 0x3ae00a85, 0xe9cbc7a0, 0x595afe65, 0x631c7d41, 0xaf34a743}},
    {.name = "Purple", .parts = {0x360cc493, 0x38edd550, 0x41e31298, 0x615171dc, 0xb2ae679f, 0x65f27ff6}},
    {.name = "Magenta", .parts = {0x492dc765, 0x8ff9c316, 0xa7f98152, 0xc5cbc48d, 0xc0cbb10, 0x6f9f3343}},
    {.name = "Hot pink", .parts = {0x666809c5, 0x824ce3fb, 0x446817d4, 0x143cc79c, 0xa387b615, 0x13107b2b}},
    {.name = "Black", .parts = {0xcd483452, 0x7d72166d, 0x82b443e2, 0xd063ced8, 0x26c65390, 0xd9359958}},
    {.name = "Dark grey", .parts = {0x56af9f80, 0xe3b32568, 0xd3a5ff32, 0x3cfc8fd0, 0x64b61fb8, 0xbe9d1cae}},
    {.name = "Grey", .parts = {0x40e07cac, 0x3ccb9b04, 0x824745fc, 0x19bd9a77, 0x926f0e42, 0x8ddd1490}},
    {.name = "Silver", .parts = {0x7ae9878c, 0xc10ba4ac, 0x5d9dbd0b, 0x6d0e5c30, 0xd398709a, 0xad174a74}},
    {.name = "White", .parts = {0xbf536a49, 0x5fa909bf, 0xfdcfc205, 0x1bab7252, 0xac499a0a, 0xba1cce2d}},
    {.name = "Cream", .parts = {0x2548eab1, 0xde767feb, 0x374ded92, 0xb44e75a, 0x64440913, 0xc3848081}},
    {.name = "Beige", .parts = {0xe72ba734, 0x341451de, 0x8d40d5d0, 0x5ce34825, 0x3094eb91, 0xa973851e}},
    {.name = "Brown", .parts = {0x634dfb92, 0x82adaf7a, 0x4ef2ab88, 0xad53a3fa, 0x51e11e6f, 0x3c3a28b1}},
    {.name = "Bronze", .parts = {0xf7fc7cc2, 0xa6a01a37, 0x16ee696f, 0x90cb6b55, 0x9ad58612, 0xd77c75ad}},
    {.name = "Gold", .parts = {0x86171a9, 0x5d1059c8, 0xb51c9ee9, 0x36e4cb68, 0x23525f0a, 0xe9790625}},
    {.name = "Dark red", .parts = {0xc25df5f3, 0x347bf5bc, 0xa9e6538d, 0x9054e6c9, 0xef3ea761, 0x3def5d30}},
    {.name = "Dark purple", .parts = {0x74df1045, 0xb5ce070f, 0x27dfafb3, 0xfd2d9c72, 0x4c19fab1, 0x62a07528}},
    {.name = "Navy blue", .parts = {0xfd191627, 0x613143f7, 0x26835adb, 0x31e8a225, 0xe84ef5a2, 0xa8c6fd11}},
    {.name = "Dark green", .parts = {0xc46c1698, 0xf6728940, 0x6876ce1e, 0x675ff06f, 0x6efce81a, 0x45507676}},
    {.name = "Olive", .parts = {0xb40adb77, 0x65153ed5, 0x95d92f4b, 0xa51ad223, 0x3034feda, 0xdebfe97e}},
};

constexpr PaintFinish finishes[] = {
    {.name = "Gloss", .parts = {0xfb76ceb1, 0x6fdfbf3f, 0xf33fd98e}},
    {.name = "Metallic", .parts = {0x11682522, 0x642a68ca, 0xde2f9a81}},
    {.name = "Matte", .parts = {0x630af3e6, 0xf36e3644, 0xfe2c6d59}},
    {.name = "Satin", .parts = {0xe3f888f4, 0xcdc6cd1e, 0x2cc959a4}},
    {.name = "Matte metallic", .parts = {0x3ec79964, 0x3afa0810, 0x19a3fa89}},
    {.name = "Satin metallic", .parts = {0xb9fdd85a, 0x9edc4db3, 0x14be0963}},
    {.name = "Chrome", .parts = {0xd7d4faba, 0xe82e4e98, 0x147395c8}},
};

} // namespace

const ol::List<const PaintColour> paintColours = colours;
const ol::List<const PaintFinish> paintFinishes = finishes;
