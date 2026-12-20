// SPDX-License-Identifier: GPL-3.0-or-later
// Dead Aim, a part of mod.cpp (included there in order, inside its namespace): Auto Gadgets: Fire
// at a gadget's target uses that gadget, then the weapon comes back.

// ---------------------------------------------------------------------------------------------
// Auto Gadgets
// ---------------------------------------------------------------------------------------------
//
// Fire at a gadget's target puts the gadget in hand, uses it, and gives the weapon back after.
// Adapted from Joebannerlord's Auto Gadgets (GPL-3.0-or-later,
// https://github.com/Joebannerlord/openRAC-RC2-AutoGadget): the guards for an equip; the gadget
// asked for with Circle held up until it is in hand, then pressed for it; the press kept from the
// game until Fire is let go; the wrench's menu choice put back. Its temporary equip and Circle
// replay came from glawks' Auto Swingshot for Ratchet & Clank (MIT,
// https://github.com/glawks/auto-swingshot; LICENSE-AUTO-SWINGSHOT), as does the Swingshot's rule
// for putting it away (on foot, Fire up a moment). Whether a target is there before the gadget is
// in hand is the game's own search, the level's copy called (docs/notes/rac2-auto-gadgets.md).


constexpr int kWrenchItem = 10;
constexpr std::int16_t kWrenchClass = 71;  // the wrench's moby in his hand
constexpr BootData kHeroHandButton = kHero + 0x1230;      // u32: the button the item in hand answers (0x20 Circle)
constexpr BootData kHeroMelee = kHero + 0x1239;           // u8: a melee swing; +1 the wrench thrown
constexpr BootData kHeroHandBusy = kHero + 0x123C;        // u8: 2 with the wrench away and the tick it is caught (an item asked for is dropped)
constexpr BootData kHeroHandMode = kHero + 0x1244;        // s32: 2 the item in hand live, 3 being put away
constexpr BootData kHeroTractorLatch = kHero + 0x5C0;     // u32: what the Tractor Beam holds
constexpr BootData kHeroGravityMode = kHero + 0x22C3;     // u8: his gravity: 0 down, 1 a strip's axis, 2 a center (a planetoid)
constexpr BootData kHeroWrenchForced = kHero + 0x22B7;    // u8: the wrench forced on him (ledges, hurt)
constexpr BootData kHeroItemBusy = kHero + 0x22B8;        // u8: the item's animation running
constexpr BootData kHeroBlocked = kHero + 0x22BC;         // u8: equip requests ignored (mid-swing)
constexpr BootData kHeroTucked = kHero + 0x22BF;          // u8: the item tucked away
constexpr BootData kHeroRequest = kHero + 0x22C8;         // s32: the item asked for (ApplyHeroEquipmentRequest)
constexpr BootData kHeroChosen = kHero + 0x22E4;          // s32: the item chosen for the hand
// g_menu_choice_table[0] (s32; a boot address, moved with the disc as every BootData is): the item Circle draws from the wrench.
constexpr BootData kMenuChoice{0x001A7398};
constexpr ByDisc kOwned{0x001A7AF8, 0x001A7B00, 0x001A7B80};       // u8 an item: owned
constexpr int kAutoTimeout = 100;  // ticks for the game to answer an equip (Joe's and glawks')
constexpr int kThermanatorUp = 18;  // ticks in hand (the hand's count, every disc) by which the Thermanator, ready, has its target if there is one (10 to 13 seen)
constexpr int kSwingRest = 15;     // ticks on foot with Fire up before the Swingshot goes away (glawks')
constexpr int kMeterTicks = 180;   // the Thermanator stays out after a freeze, its meter read (Joe's 3 s)
constexpr int kCaptureTicks = 300; // the Hypnomatic's capture: the robot's control expected within
constexpr BootData kHeroHandAge = kHero + 0x1240;         // s32: ticks the item in hand has been live
constexpr BootData kHeroAttachment = kHero + 0xC80;       // f32[4]: his hand's attachment point
constexpr BootData kHeroLockTarget = kHero + 0x1450;      // u32: the lock-on target (the Hypnomatic's search returns it first)
constexpr BootData kHeroCaptureTimer = kHero + 0x1E0;     // s16: set as the Hypnomatic's beam takes a robot
// The camera block's eye (+0x140) and follow matrix (+0x370), level 0's program (the Hypnomatic aims by them).
constexpr ByDisc kCameraBlock{0x001B8C80, 0x001B8C00, 0x001B8CC0};

// The Swingshot's and the Hypnomatic's mobys, in his hand.
constexpr std::int16_t kSwingshotClass = 0xD0, kHypnomaticClass = 0x950;

struct GadgetInfo {
    const char* name;
    int item;
    std::int16_t hand;  // its moby's class, in his hand
};
constexpr GadgetInfo kGadgets[] = {
    {"", 0, 0},
    {"Swingshot", 13, kSwingshotClass},
    {"Dynamo", 36, 0x825},
    {"Tractor Beam", 46, 0xBC},
    {"Thermanator", 39, 0xFB0},
    {"Hypnomatic", 55, kHypnomaticClass},
};
const GadgetInfo& gadget_info(Gadget g) { return kGadgets[static_cast<int>(g)]; }

// Whether the Gadgets setting has `g` equip itself: All Auto every one, Auto Swing the Swingshot,
// Auto No-Swing all but it; Manual and D-Pad none.
bool auto_takes(AutoTier tier, Gadget g) {
    switch (tier) {
        case AutoTier::All: return true;
        case AutoTier::Swingshot: return g == Gadget::Swingshot;
        case AutoTier::NoSwing: return g != Gadget::Swingshot;
        default: return false;
    }
}
bool auto_on(AutoTier tier) { return tier == AutoTier::All || tier == AutoTier::Swingshot || tier == AutoTier::NoSwing; }

// The Swingshot's targets, as the game's three finders leave them (> 0 one in reach): a swing node
// (class 0x2F6), a node that pulls him to it (0x323), a blue target (0x99D).
constexpr BootData kSwingNodeReady = kHero + 0xAA8;   // s32
constexpr BootData kPullNodeReady = kHero + 0xADE;    // s16
constexpr BootData kBlueTargetReady = kHero + 0xB14;  // s32
// The game's searches, each level's copy (config/levels/functions.tsv; v2.00's matched by
// fingerprint): the Swingshot's three finders, the Dynamo's (FindNearestEligibleTarget), the
// Tractor Beam's (SelectBestEligibleTarget) and their scorer (hero_score_target_by_heading).
constexpr PerLevel kSwingFinder{
    {0x2C3E18, 0, 0x2C7298, 0x2C6A40, 0x2E7740, 0x2DC698, 0x303598, 0x2BE2A8,
     0x2D2A10, 0x2C30B8, 0x2DEB98, 0x2D8A30, 0x2C8708, 0x2CEA38, 0x2CB718, 0x2DCC98,
     0x2C0700, 0x2C4FB8, 0x2DFDB8, 0x2C4030, 0x2D7268, 0, 0x2C93D0, 0x2CDAB0,
     0x2C2F18, 0x2D7018, 0x2C4598, 0, 0, 0, 0x2CAC18},
    {0x2C4098, 0, 0x2C7598, 0x2C6DC0, 0x2E7A60, 0x2DC918, 0x303918, 0x2BE4C0,
     0x2D2D30, 0x2C3350, 0x2DEE18, 0x2D8D40, 0x2C8910, 0x2CED30, 0x2CBA18, 0x2DCF18,
     0x2C0988, 0x2C52B0, 0x2E0030, 0x2C4240, 0x2D74E8, 0, 0x2C9658, 0x2CDD38,
     0x2C3198, 0x2D7298, 0x2C4898, 0, 0, 0, 0x2CAD98},
    {0x2C3FB8, 0, 0x2C7438, 0x2C6BA0, 0x2E78E0, 0x2DC7B8, 0x3037B8, 0x2BE400, 0x2D2BB0, 0x2C3240,
     0x2DECB8, 0x2D8B70, 0x2C8790, 0x2CEBD8, 0x2CB8B8, 0x2DCE38, 0x2C07E8, 0x2C5158, 0x2DFF28, 0x2C4108,
     0x2D7458, 0, 0x2C9500, 0x2CDBE0, 0x2C3038, 0x2D7138, 0x2C47B8, 0, 0, 0,
     0x2CADB8}};
constexpr PerLevel kPullFinder{
    {0x2C3BB0, 0, 0x2C7030, 0x2C67D8, 0x2E74D8, 0x2DC430, 0x303330, 0x2BE040,
     0x2D27A8, 0x2C2E50, 0x2DE930, 0x2D87C8, 0x2C84A0, 0x2CE7D0, 0x2CB4B0, 0x2DCA30,
     0x2C0498, 0x2C4D50, 0x2DFB50, 0x2C3DC8, 0x2D7000, 0, 0x2C9168, 0x2CD848,
     0x2C2CB0, 0x2D6DB0, 0x2C4330, 0, 0, 0, 0x2CA9B0},
    {0x2C3E30, 0, 0x2C7330, 0x2C6B58, 0x2E77F8, 0x2DC6B0, 0x3036B0, 0x2BE258,
     0x2D2AC8, 0x2C30E8, 0x2DEBB0, 0x2D8AD8, 0x2C86A8, 0x2CEAC8, 0x2CB7B0, 0x2DCCB0,
     0x2C0720, 0x2C5048, 0x2DFDC8, 0x2C3FD8, 0x2D7280, 0, 0x2C93F0, 0x2CDAD0,
     0x2C2F30, 0x2D7030, 0x2C4630, 0, 0, 0, 0x2CAB30},
    {0x2C3D50, 0, 0x2C71D0, 0x2C6938, 0x2E7678, 0x2DC550, 0x303550, 0x2BE198, 0x2D2948, 0x2C2FD8,
     0x2DEA50, 0x2D8908, 0x2C8528, 0x2CE970, 0x2CB650, 0x2DCBD0, 0x2C0580, 0x2C4EF0, 0x2DFCC0, 0x2C3EA0,
     0x2D71F0, 0, 0x2C9298, 0x2CD978, 0x2C2DD0, 0x2D6ED0, 0x2C4550, 0, 0, 0,
     0x2CAB50}};
constexpr PerLevel kBlueFinder{
    {0x2C40C0, 0, 0x2C7540, 0x2C6CE8, 0x2E79E8, 0x2DC940, 0x303840, 0x2BE550,
     0x2D2CB8, 0x2C3360, 0x2DEE40, 0x2D8CD8, 0x2C89B0, 0x2CECE0, 0x2CB9C0, 0x2DCF40,
     0x2C09A8, 0x2C5260, 0, 0x2C42D8, 0x2D7510, 0, 0x2C9678, 0x2CDD58,
     0x2C31C0, 0x2D72C0, 0x2C4840, 0, 0, 0, 0x2CAEC0},
    {0x2C4340, 0, 0x2C7840, 0x2C7068, 0x2E7D08, 0x2DCBC0, 0x303BC0, 0x2BE768,
     0x2D2FD8, 0x2C35F8, 0x2DF0C0, 0x2D8FE8, 0x2C8BB8, 0x2CEFD8, 0x2CBCC0, 0x2DD1C0,
     0x2C0C30, 0x2C5558, 0, 0x2C44E8, 0x2D7790, 0, 0x2C9900, 0x2CDFE0,
     0x2C3440, 0x2D7540, 0x2C4B40, 0, 0, 0, 0x2CB040},
    {0x2C4260, 0, 0x2C76E0, 0x2C6E48, 0x2E7B88, 0x2DCA60, 0x303A60, 0x2BE6A8, 0x2D2E58, 0x2C34E8,
     0x2DEF60, 0x2D8E18, 0x2C8A38, 0x2CEE80, 0x2CBB60, 0x2DD0E0, 0x2C0A90, 0x2C5400, 0, 0x2C43B0,
     0x2D7700, 0, 0x2C97A8, 0x2CDE88, 0x2C32E0, 0x2D73E0, 0x2C4A60, 0, 0, 0,
     0x2CB060}};
constexpr PerLevel kDynamoSearch{
    {0x3B1A38, 0x3ABBF8, 0x3BC6D0, 0x3B88E0, 0x3D9420, 0x3C6DC0, 0x3F9638, 0x3A8F48,
     0x3C3F28, 0x3B4B38, 0x3C94E0, 0x3C92E8, 0x3BA750, 0x3BECE8, 0x3BE5D8, 0x3CD920,
     0x3AFE88, 0x3B8950, 0x3D31A0, 0x3B3858, 0x3D24C8, 0, 0x3BF100, 0x3C6E00,
     0x3A68F8, 0x3BFA60, 0x3B0DA8, 0, 0, 0, 0x3B2200},
    {0x3B2E78, 0x3ACFF8, 0x3BDB60, 0x3B9E20, 0x3DA810, 0x3C82A0, 0x3FAB80, 0x3AA228,
     0x3C5378, 0x3B5EA8, 0x3CA9C0, 0x3CA7E8, 0x3BBA28, 0x3C01A0, 0x3BFAA0, 0x3CEE08,
     0x3B12C8, 0x3B9E10, 0x3D45D0, 0x3B4A88, 0x3D38E0, 0, 0x3C0540, 0x3C8240,
     0x3A7D30, 0x3C0F40, 0x3B2268, 0, 0, 0, 0x3B3480},
    {0x3B5328, 0x3AF3A8, 0x3C00C0, 0x3BC378, 0x3DCDB8, 0x3CA7A8, 0x3FD028, 0x3AC6C8, 0x3C78E0, 0x3B8470,
     0x3CCEE8, 0x3CCC58, 0x3BDF90, 0x3C2640, 0x3C1F50, 0x3D13C0, 0x3B3768, 0x3BC328, 0x3D6AA0, 0x3B6F60,
     0x3D5FA8, 0, 0x3C2A68, 0x3CA828, 0x3AA0F0, 0x3C3398, 0x3B4750, 0, 0, 0,
     0x3B5A60}};
constexpr PerLevel kTractorSearch{
    {0x2AE888, 0x2AF340, 0x2B1B88, 0x2B4148, 0x2D4D70, 0x2C7108, 0x2EDE88, 0x2AD6A8,
     0x2BFF38, 0x2B12D8, 0x2C9608, 0x2C6C10, 0x2B40C0, 0x2B9690, 0x2B6008, 0x2C7708,
     0x2AED68, 0x2AFC10, 0x2CBBB0, 0x2B1690, 0x2C1618, 0, 0x2B2F40, 0x2B7640,
     0x2AD988, 0x2C1A88, 0x2AEE88, 0, 0, 0, 0x2B5688},
    {0x2AE900, 0x2AF4B8, 0x2B1C80, 0x2B42C0, 0x2D4EE8, 0x2C7180, 0x2EE000, 0x2AD720,
     0x2C00B0, 0x2B13D0, 0x2C9680, 0x2C6D88, 0x2B4138, 0x2B9788, 0x2B6100, 0x2C7780,
     0x2AEDE0, 0x2AFD08, 0x2CBC28, 0x2B1708, 0x2C1690, 0, 0x2B2FB8, 0x2B76B8,
     0x2ADA00, 0x2C1B00, 0x2AEF80, 0, 0, 0, 0x2B5600},
    {0x2AE770, 0x2AF228, 0x2B1A70, 0x2B4030, 0x2D4CD8, 0x2C6F70, 0x2EDDF0, 0x2AD610, 0x2BFEA0, 0x2B1240,
     0x2C9470, 0x2C6B78, 0x2B3F28, 0x2B9578, 0x2B5EF0, 0x2C75F0, 0x2AEBD0, 0x2AFAF8, 0x2CBA68, 0x2B1548,
     0x2C1550, 0, 0x2B2DA8, 0x2B74A8, 0x2AD7F0, 0x2C18F0, 0x2AEDF0, 0, 0, 0,
     0x2B5570}};
constexpr PerLevel kTargetScore{
    {0x2AE388, 0x2AEE40, 0x2B1688, 0x2B3C48, 0x2D4870, 0x2C6C08, 0x2ED988, 0x2AD1A8,
     0x2BFA38, 0x2B0DD8, 0x2C9108, 0x2C6710, 0x2B3BC0, 0x2B9190, 0x2B5B08, 0x2C7208,
     0x2AE868, 0x2AF710, 0x2CB6B0, 0x2B1190, 0x2C1118, 0, 0x2B2A40, 0x2B7140,
     0x2AD488, 0x2C1588, 0x2AE988, 0, 0, 0, 0x2B5188},
    {0x2AE400, 0x2AEFB8, 0x2B1780, 0x2B3DC0, 0x2D49E8, 0x2C6C80, 0x2EDB00, 0x2AD220,
     0x2BFBB0, 0x2B0ED0, 0x2C9180, 0x2C6888, 0x2B3C38, 0x2B9288, 0x2B5C00, 0x2C7280,
     0x2AE8E0, 0x2AF808, 0x2CB728, 0x2B1208, 0x2C1190, 0, 0x2B2AB8, 0x2B71B8,
     0x2AD500, 0x2C1600, 0x2AEA80, 0, 0, 0, 0x2B5100},
    {0x2AE270, 0x2AED28, 0x2B1570, 0x2B3B30, 0x2D47D8, 0x2C6A70, 0x2ED8F0, 0x2AD110, 0x2BF9A0, 0x2B0D40,
     0x2C8F70, 0x2C6678, 0x2B3A28, 0x2B9078, 0x2B59F0, 0x2C70F0, 0x2AE6D0, 0x2AF5F8, 0x2CB568, 0x2B1048,
     0x2C1050, 0, 0x2B28A8, 0x2B6FA8, 0x2AD2F0, 0x2C13F0, 0x2AE8F0, 0, 0, 0,
     0x2B5070}};
// The Thermanator's arc (moby_transform_joint_to_world, game_get_override_value,
// CalculateAimedLaunchVelocity, coll_trace_projectile_to_impact) and the Hypnomatic's search
// (its receiver in the aim cone, or the lock-on target).
constexpr PerLevel kJoint{
    {0x311580, 0x307390, 0x315618, 0x312898, 0x332928, 0x329960, 0x3514C8, 0x307940,
     0x31E680, 0x30D8D0, 0x32C068, 0x323958, 0x315148, 0x31B858, 0x318ED0, 0x32A188,
     0x30AD48, 0x312008, 0x32C5E0, 0x30F168, 0x326528, 0, 0x316B30, 0x31B248,
     0x30F888, 0x323CB8, 0x311708, 0, 0, 0, 0x317EF8},
    {0x3127C8, 0x308580, 0x3168E0, 0x313BE0, 0x333B18, 0x32ABB8, 0x352810, 0x308A28,
     0x31F7C8, 0x30EA40, 0x32D2C0, 0x324B40, 0x316220, 0x31CB18, 0x31A198, 0x32B3E0,
     0x30BF90, 0x3132C8, 0x32D808, 0x310188, 0x327768, 0, 0x317D78, 0x31C490,
     0x310AD0, 0x324F10, 0x3129D0, 0, 0, 0, 0x318F80},
    {0x313480, 0x309088, 0x3175F8, 0x3147F0, 0x334810, 0x32B7E0, 0x353408, 0x309668, 0x320498, 0x30F718,
     0x32DEE8, 0x3257B8, 0x316EE0, 0x31D728, 0x31ADD0, 0x32C088, 0x30CB30, 0x313F30, 0x32E460, 0x310DB8,
     0x328538, 0, 0x318968, 0x31D080, 0x3116D8, 0x325B38, 0x3136A8, 0, 0, 0,
     0x319D60}};
constexpr PerLevel kOverrideValue{
    {0x37FEB8, 0x376178, 0x387668, 0x381428, 0x3A5BD8, 0x3950A8, 0x3C3598, 0x375F90,
     0x3907F0, 0x37D3E0, 0x396D88, 0x394720, 0x385730, 0x389818, 0x38A668, 0x39BA10,
     0x377B80, 0x3834E0, 0x39E2E8, 0x37E010, 0x397FE8, 0, 0x383638, 0x387D50,
     0x377140, 0x38EF50, 0x37F660, 0, 0, 0, 0x3805E8},
    {0x381320, 0x377590, 0x388B50, 0x382990, 0x3A6FF0, 0x396518, 0x3C4B08, 0x377298,
     0x391C68, 0x37E778, 0x3981F8, 0x395B30, 0x386A30, 0x38ACF8, 0x38BB58, 0x39CE88,
     0x378FE8, 0x3849C8, 0x39F730, 0x37F258, 0x399448, 0, 0x384AA0, 0x3891B8,
     0x3785A0, 0x3903C0, 0x380B48, 0, 0, 0, 0x381890},
    {0x382CF0, 0x378DB0, 0x38A5A0, 0x3842D8, 0x3A8A20, 0x397EA0, 0x3C6458, 0x378BF0, 0x393690, 0x3801A8,
     0x399B80, 0x397500, 0x388428, 0x38C620, 0x38D4A8, 0x39E8D8, 0x37A8A0, 0x386368, 0x3A10A0, 0x380BA0,
     0x39AF50, 0, 0x3863E8, 0x38AB00, 0x379E78, 0x391D10, 0x382538, 0, 0, 0,
     0x383340}};
constexpr PerLevel kArc{
    {0x37CEE8, 0x3731A8, 0x384698, 0x37E458, 0x3A2C08, 0x3920D8, 0x3C05C8, 0x372FC0,
     0x38D820, 0x37A410, 0x393DB8, 0x391750, 0x382760, 0x386848, 0x387698, 0x398A40,
     0x374BB0, 0x380510, 0x39B318, 0x37B040, 0x395018, 0, 0x380668, 0x384D80,
     0x374170, 0x38BF80, 0x37C690, 0, 0, 0, 0x37D618},
    {0x37E328, 0x374598, 0x385B58, 0x37F998, 0x3A3FF8, 0x393520, 0x3C1B10, 0x3742A0,
     0x38EC70, 0x37B780, 0x395200, 0x392B38, 0x383A38, 0x387D00, 0x388B60, 0x399E90,
     0x375FF0, 0x3819D0, 0x39C738, 0x37C260, 0x396450, 0, 0x381AA8, 0x3861C0,
     0x3755A8, 0x38D3C8, 0x37DB50, 0, 0, 0, 0x37E898},
    {0x37FC20, 0x375CE0, 0x3874D0, 0x381208, 0x3A5950, 0x394DD0, 0x3C3388, 0x375B20, 0x3905C0, 0x37D0D8,
     0x396AB0, 0x394430, 0x385358, 0x389550, 0x38A3D8, 0x39B808, 0x3777D0, 0x383298, 0x39DFD0, 0x37DAD0,
     0x397E80, 0, 0x383318, 0x387A30, 0x376DA8, 0x38EC40, 0x37F468, 0, 0, 0,
     0x380270}};
constexpr PerLevel kArcHit{
    {0x37D548, 0x373808, 0x384CF8, 0x37EAB8, 0x3A3268, 0x392738, 0x3C0C28, 0x373620,
     0x38DE80, 0x37AA70, 0x394418, 0x391DB0, 0x382DC0, 0x386EA8, 0x387CF8, 0x3990A0,
     0x375210, 0x380B70, 0x39B978, 0x37B6A0, 0x395678, 0, 0x380CC8, 0x3853E0,
     0x3747D0, 0x38C5E0, 0x37CCF0, 0, 0, 0, 0x37DC78},
    {0x37E988, 0x374BF8, 0x3861B8, 0x37FFF8, 0x3A4658, 0x393B80, 0x3C2170, 0x374900,
     0x38F2D0, 0x37BDE0, 0x395860, 0x393198, 0x384098, 0x388360, 0x3891C0, 0x39A4F0,
     0x376650, 0x382030, 0x39CD98, 0x37C8C0, 0x396AB0, 0, 0x382108, 0x386820,
     0x375C08, 0x38DA28, 0x37E1B0, 0, 0, 0, 0x37EEF8},
    {0x380280, 0x376340, 0x387B30, 0x381868, 0x3A5FB0, 0x395430, 0x3C39E8, 0x376180, 0x390C20, 0x37D738,
     0x397110, 0x394A90, 0x3859B8, 0x389BB0, 0x38AA38, 0x39BE68, 0x377E30, 0x3838F8, 0x39E630, 0x37E130,
     0x3984E0, 0, 0x383978, 0x388090, 0x377408, 0x38F2A0, 0x37FAC8, 0, 0, 0,
     0x3808D0}};
constexpr PerLevel kHypnoSearch{
    {0x3B8E58, 0x3B3380, 0x3C6348, 0x3C9138, 0x3E6FE8, 0x3CE120, 0x404AC8, 0x3AFC98,
     0x3D20D0, 0x3C1B38, 0x3D0840, 0x3D1438, 0x3C5310, 0x3C7A58, 0x3CA160, 0x3D4C80,
     0x3B8098, 0x3C8C78, 0x3DB440, 0x3BF4E0, 0x3DC4F0, 0, 0x3C5E50, 0x3CDB50,
     0x3AD648, 0x3C6DC0, 0x3B7AF8, 0, 0, 0, 0x3BF500},
    {0x3BA2A0, 0x3B4788, 0x3C78A0, 0x3CA740, 0x3E84A0, 0x3CF608, 0x406018, 0x3B0F80,
     0x3D3528, 0x3C2F70, 0x3D1D28, 0x3D2940, 0x3C66B0, 0x3C8F18, 0x3CB630, 0x3D6170,
     0x3B94E0, 0x3CA200, 0x3DC878, 0x3C0718, 0x3DD9D0, 0, 0x3C7298, 0x3CEF98,
     0x3AEA88, 0x3C82A8, 0x3B8FC0, 0, 0, 0, 0x3BFA88},
    {0x3BCA00, 0x3B6E38, 0x3CA138, 0x3CD178, 0x3EAE98, 0x3D1DD0, 0x408890, 0x3B36D0, 0x3D6080, 0x3C5A38,
     0x3D4510, 0x3D5060, 0x3C8FA0, 0x3CB6A0, 0x3CDF38, 0x3D89E8, 0x3BBC30, 0x3CCEB0, 0x3DEFF8, 0x3C3170,
     0x3E03D0, 0, 0x3C9A70, 0x3D1830, 0x3B10F8, 0x3CA9C0, 0x3BB758, 0, 0, 0,
     0x3C32B8}};

bool item_owned(const openrac::Mod& mod, const openrac::Memory& memory, int item) {
    return item == kWrenchItem || (item > 0 && item < 56 && memory.read<std::uint8_t>(boot_global(mod, kOwned) + item) != 0);
}

// The Swingshot's node where the camera looks. Going Commando (and Up Your Arsenal, Deadlocked)
// pick a node off his body's heading, which the Modern camera's view need not be: standing, turning
// the camera at a node did nothing. So the nodes are found by the view (within 30 u, 35 degrees of
// it across, nearest first by the game's own score, distance x (1 + angle)), and
// each is checked by the game's three finders with his heading turned to it (then put back): only
// a node the game itself would swing to, in reach, in sight from his feet, and the one its choice
// between swing and pull nodes takes, is offered (docs/notes/rac3-camera-review.md, 6).
// Aiming or looking (states 1, 0x1D) the game measures from the camera itself: left to it.
constexpr std::int16_t kSwingNode = 0x2F6, kPullNode = 0x323, kBlueTarget = 0x99D;
constexpr BootData kSwingNodePick = kHero + 0xAA4, kPullNodePick = kHero + 0xAD0, kBlueTargetPick = kHero + 0xB10;
constexpr BootData kSwingNodeScore = kHero + 0xAC4, kPullNodeScore = kHero + 0xAD8;
constexpr BootData kHeroTurnGoal = kHero + 0x1A0, kHeroTurnCarry = kHero + 0x1A4;  // f32: his turn's goal; its carried turn
constexpr float kSwingReach = 30.0f, kSwingCone = 35.0f * kDeg;

struct SwingPick {
    gaddr node = 0;
    float yaw = 0;  // his heading to it
};

// Whether the game's finders, with his heading `yaw`, take `node` (and it wins their choice).
bool swing_takes(const openrac::Mod& mod, const openrac::Memory& memory, const gaddr (&finders)[3], gaddr node, float yaw) {
    const float heading = memory.read<float>(kHeroFacing);
    memory.write<float>(kHeroFacing, yaw);
    for (const gaddr at : finders) {
        const auto find = at != 0 ? mod.function_at<int (*)()>(at) : nullptr;
        if (find != nullptr) find();
    }
    memory.write<float>(kHeroFacing, heading);
    const bool swing = memory.read<std::int32_t>(kSwingNodeReady) > 0, pull = memory.read<std::int16_t>(kPullNodeReady) > 0;
    const float swing_score = memory.read<float>(kSwingNodeScore), pull_score = memory.read<float>(kPullNodeScore);
    if (swing && memory.read<gaddr>(kSwingNodePick) == node) return !(pull && pull_score < swing_score);
    if (pull && memory.read<gaddr>(kPullNodePick) == node) return !(swing && swing_score < pull_score);
    return finders[2] != 0 && memory.read<std::int32_t>(kBlueTargetReady) > 0 && memory.read<gaddr>(kBlueTargetPick) == node;
}

SwingPick swing_pick(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr finders[3] = {level_function(mod, kSwingFinder), level_function(mod, kPullFinder),
                              level_function(mod, kBlueFinder)};
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    const gaddr camera = find_camera(mod);
    if (finders[0] == 0 || camera == 0 || state == 1 || state == 0x1D) return {};
    const V3 view = read_v3(memory, camera), hero = read_v3(memory, kHeroPosition);
    if (view.x * view.x + view.y * view.y < 1e-4f) return {};
    const float view_yaw = std::atan2(view.y, view.x);
    std::vector<std::pair<float, gaddr>> near;
    for (const gaddr m : moby_table(mod, memory)) {
        const std::int16_t cls = memory.read<std::int16_t>(m + kMobyClass);
        if ((cls != kSwingNode && cls != kPullNode && cls != kBlueTarget) || memory.read<std::uint8_t>(m + 0x20) >= 0x80) continue;
        const V3 at = read_v3(memory, m + 0x10);
        const float dist = length(vec::sub(at, hero));
        if (dist > kSwingReach) continue;
        // Across only, as the game measures its own cone (the height is the finders' to judge).
        const float angle = std::fabs(wrap_pi(std::atan2(at.y - hero.y, at.x - hero.x) - view_yaw));
        if (angle > kSwingCone) continue;
        near.emplace_back(dist * (1.0f + angle), m);
    }
    std::sort(near.begin(), near.end());
    const KeepCollision keep(mod, memory);
    if (!keep.ok()) return {};
    for (std::size_t i = 0; i < near.size() && i < 4; ++i) {
        const gaddr m = near[i].second;
        const float yaw = std::atan2(memory.read<float>(m + 0x14) - hero.y, memory.read<float>(m + 0x10) - hero.x);
        if (swing_takes(mod, memory, finders, m, yaw)) return {m, yaw};
    }
    return {};
}

// His heading turned to the node for the press (the swing's start eases him round from there).
void face_node(const openrac::Memory& memory, float yaw) {
    memory.write<float>(kHeroFacing, yaw);
    memory.write<float>(kHeroTurnGoal, yaw);
    memory.write<float>(kHeroTurnCarry, 0.0f);
}

// The Dynamo's target now: the game's search (it looks from the camera), an activator not used.
gaddr dynamo_target(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr at = level_function(mod, kDynamoSearch);
    const auto search = at != 0 ? mod.function_at<gaddr (*)()>(at) : nullptr;
    if (search == nullptr) return 0;
    const KeepCollision keep(mod, memory);
    if (!keep.ok()) return 0;
    const gaddr t = search();
    if (!moby_live(memory, t)) return 0;
    const std::int16_t cls = memory.read<std::int16_t>(t + kMobyClass);
    return (cls == 0xCB5 || cls == 0x12EA) && memory.read<std::uint8_t>(t + 0x20) != 2 ? t : 0;
}

// The Tractor Beam's line of sight, as the game tests it: from the target, half a unit up, to him.
bool tractor_sees(const openrac::Mod& mod, const openrac::Memory& memory, gaddr t) {
    const gaddr at = coll_line_function(mod);
    const auto line = at != 0 ? mod.function_at<int (*)(gaddr, gaddr, std::uint32_t, gaddr, gaddr)>(at) : nullptr;
    if (line == nullptr) return false;
    openrac::StackFrame frame(mod, 0x10);
    for (int k = 0; k < 4; ++k) memory.write<float>(frame.address() + 4 * k, memory.read<float>(t + 0x10 + 4 * k));
    memory.write<float>(frame.address() + 8, memory.read<float>(t + 0x18) + 0.5f);
    return line(frame.address(), kHero + 0xE0, 2, t, 0) == 0;
}

// Oozla's boxes (0xACB, 0xACC): ready, and within their own reach of him.
bool box_class(std::int16_t cls) { return cls == 0xACB || cls == 0xACC; }
bool box_in_reach(const openrac::Memory& memory, gaddr t) {
    const gaddr pv = memory.read<gaddr>(t + kMobyVars);
    if (!in_ram(pv) || memory.read<std::uint8_t>(t + 0x20) != 1) return false;
    const float reach = memory.read<float>(pv + 0x88);
    float d = 0;
    for (int k = 0; k < 3; ++k) {
        const float e = memory.read<float>(t + 0x10 + 4 * k) - memory.read<float>(kHeroPosition + 4 * k);
        d += e * e;
    }
    return std::isfinite(reach) && std::sqrt(d) < reach;
}

struct TractorPick {
    gaddr target = 0;
    bool listed = true;  // the game's own search returns it (else a box it will list shortly)
};

// The Tractor Beam's target now: the game's search, with the game's arguments (its targets, 20 u,
// 30 degrees about his heading, 40 up and down) and its line of sight. Oozla's boxes update the flag
// that lists them only every 16 ticks: one in reach is found by the game's scorer, and pressed for
// once the game lists it (Joe's).
TractorPick tractor_target(const openrac::Mod& mod, const openrac::Memory& memory) {
    if (memory.read<gaddr>(kHeroTractorLatch) != 0) return {};
    const gaddr at = level_function(mod, kTractorSearch);
    const auto search = at != 0 ? mod.function_at<gaddr (*)(gaddr, int, int, float, float, float, float)>(at) : nullptr;
    if (search == nullptr) return {};
    const KeepCollision keep(mod, memory);
    if (!keep.ok()) return {};
    constexpr float kYawCone = 0.5235988f, kPitchCone = 0.6981317f;
    const float yaw = memory.read<float>(kHeroFacing);
    const bool oozla = mod.play_status().level == 1;
    const gaddr t = search(kHero, 21, 0, 20.0f, yaw, kYawCone, kPitchCone);
    if (moby_live(memory, t) && moby_kind(memory, t) == 21
        && (!oozla || !box_class(memory.read<std::int16_t>(t + kMobyClass)) || box_in_reach(memory, t))) {
        return tractor_sees(mod, memory, t) ? TractorPick{t, true} : TractorPick{};
    }
    if (!oozla || memory.read<std::uint8_t>(kHeroGravityMode) != 0) return {};
    const gaddr score_at = level_function(mod, kTargetScore);
    const auto score = score_at != 0 ? mod.function_at<float (*)(gaddr, float, float, gaddr, float, float)>(score_at) : nullptr;
    if (score == nullptr) return {};
    const Mobys mobys = moby_table(mod, memory);
    openrac::StackFrame frame(mod, 0x10);
    TractorPick best{};
    float best_score = 1e8f;
    for (const gaddr m : mobys) {
        if (!moby_live(memory, m) || !box_class(memory.read<std::int16_t>(m + kMobyClass)) || moby_kind(memory, m) != 21
            || memory.read<std::uint8_t>(m + 0x31) == 0 || (memory.read<std::uint16_t>(m + 0x34) & 2) != 0 || !box_in_reach(memory, m)) {
            continue;
        }
        const float value = score(m, yaw, 20.0f, frame.address(), kYawCone, kPitchCone);
        if (memory.read<std::int32_t>(frame.address()) == 0 && value < best_score && tractor_sees(mod, memory, m)) {
            best = {m, false};
            best_score = value;
        }
    }
    return best;
}

// A freezable pool's or ice's grid (kind 18) the Thermanator can work now, or 0.
gaddr freeze_grid(const openrac::Memory& memory, gaddr m, bool* frozen = nullptr) {
    if (!moby_live(memory, m) || moby_kind(memory, m) != 18) return 0;
    const gaddr pv = memory.read<gaddr>(m + kMobyVars);
    if (!in_ram(pv) || memory.read<std::int16_t>(pv + 0x16) != 0) return 0;
    if (frozen != nullptr) *frozen = memory.read<std::uint8_t>(pv + 0x14) != 0;
    return m;
}

// The Thermanator's target now: the game's own arc (its reach, its launch, its trace), from his hand
// (the gadget's muzzle once it is in hand), and the grid it lands on (Joe's preview).
gaddr thermanator_target(const openrac::Mod& mod, const openrac::Memory& memory, bool in_hand, bool* frozen) {
    const gaddr joint_at = level_function(mod, kJoint), reach_at = level_function(mod, kOverrideValue);
    const gaddr arc_at = level_function(mod, kArc), hit_at = level_function(mod, kArcHit);
    if (joint_at == 0 || reach_at == 0 || arc_at == 0 || hit_at == 0) return 0;
    const auto joint = mod.function_at<void (*)(gaddr, int, gaddr)>(joint_at);
    const auto reach = mod.function_at<float (*)(float)>(reach_at);
    const auto arc = mod.function_at<void (*)(gaddr, gaddr, gaddr, float, float, float, float, gaddr)>(arc_at);
    const auto trace = mod.function_at<int (*)(gaddr, gaddr, gaddr, gaddr, gaddr, gaddr, gaddr, float)>(hit_at);
    if (joint == nullptr || reach == nullptr || arc == nullptr || trace == nullptr) return 0;
    const KeepCollision keep(mod, memory);
    if (!keep.ok()) return 0;
    openrac::StackFrame frame(mod, 0x50);
    const gaddr muzzle = frame.address(), velocity = muzzle + 0x10, point = muzzle + 0x20, normal = muzzle + 0x30, hit = muzzle + 0x40;
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    if (in_hand) {
        joint(hand, 0, muzzle);
    } else {
        for (int k = 0; k < 4; ++k) memory.write<float>(muzzle + 4 * k, memory.read<float>(kHeroAttachment + 4 * k));
    }
    const float range = reach(4.5f) + (memory.read<std::int32_t>(kHeroState) == 0x1D ? 6.5f : 0.0f);
    constexpr float kLeast = 1.0e-5f, kGravity = 0.0030555558f;
    arc(velocity, muzzle, 0, kLeast, range, 0.25f, kGravity, 0);
    memory.write<gaddr>(hit, 0);
    trace(muzzle, velocity, point, normal, hand, hit, 0, kGravity);
    return freeze_grid(memory, memory.read<gaddr>(hit), frozen);
}

// A Receiver Bot the Hypnomatic can take now: live, drawn, ready to be taken, or 0.
gaddr receiver_bot(const openrac::Memory& memory, gaddr m) {
    if (!moby_live(memory, m) || memory.read<std::int16_t>(m + kMobyClass) != 0xEE1 || memory.read<std::uint8_t>(m + 0x31) == 0) return 0;
    const gaddr pv = memory.read<gaddr>(m + kMobyVars);
    if (!in_ram(pv)) return 0;
    return (memory.read<std::uint8_t>(pv + 0x3B1) & 0x80) != 0 && memory.read<float>(pv + 0x20) > 0.0f ? m : 0;
}

// He stands so the Hypnomatic's beam can start (the game's own conditions for it).
bool hypno_footing(const openrac::Memory& memory) {
    return memory.read<std::int32_t>(kHero + 0x340) != 0 && memory.read<std::int16_t>(kHero + 0x34E) == 0
        && memory.read<std::int16_t>(kHeroCaptureTimer) == 0 && memory.read<std::int16_t>(kHero + 0x24EC) == 0;
}

// The Hypnomatic's target now: the game's search along the camera's view (35 u, 15 degrees; 5 in
// first person), with the classes its beam passes through set aside and the lock-on target not
// taken first, then the game's line along the view; within the bot's own reach (Joe's preview).
gaddr hypno_target(const openrac::Mod& mod, const openrac::Memory& memory) {
    const gaddr actor = memory.read<gaddr>(kHeroMoby);
    const gaddr search_at = level_function(mod, kHypnoSearch), line_at = coll_line_function(mod);
    if (search_at == 0 || line_at == 0 || !moby_live(memory, actor) || !hypno_footing(memory)) return 0;
    const auto search = mod.function_at<gaddr (*)(gaddr, gaddr, gaddr, float, float, float, float, float)>(search_at);
    const auto line = mod.function_at<CollLineFn>(line_at);
    if (search == nullptr || line == nullptr) return 0;
    const gaddr camera = level0_global(mod, kCameraBlock);
    const bool looking = memory.read<std::int32_t>(kHeroState) == 0x1D;
    const bool first_person = looking && (memory.read<std::uint16_t>(actor + 0x34) & 1) != 0;
    V3 origin;
    if (first_person) {
        origin = {memory.read<float>(camera + 0x140), memory.read<float>(camera + 0x144), memory.read<float>(camera + 0x148)};
    } else {
        origin = {memory.read<float>(kHeroPosition) + 0.75f * memory.read<float>(actor + 0xE0),
                  memory.read<float>(kHeroPosition + 4) + 0.75f * memory.read<float>(actor + 0xE4),
                  memory.read<float>(kHeroPosition + 8) + 0.75f * memory.read<float>(actor + 0xE8)};
    }
    V3 forward{memory.read<float>(camera + 0x370), memory.read<float>(camera + 0x374), looking ? 0.0f : memory.read<float>(camera + 0x378)};
    const float length = std::sqrt(forward.x * forward.x + forward.y * forward.y + forward.z * forward.z);
    if (!std::isfinite(length) || length < 0.001f) return 0;
    forward = {forward.x / length, forward.y / length, forward.z / length};
    openrac::StackFrame frame(mod, 0x30);
    const gaddr from = frame.address(), direction = from + 0x10, end = from + 0x20;
    const float o[3] = {origin.x, origin.y, origin.z}, f[3] = {forward.x, forward.y, forward.z};
    for (int k = 0; k < 3; ++k) {
        memory.write<float>(from + 4 * k, o[k]);
        memory.write<float>(direction + 4 * k, f[k]);
        memory.write<float>(end + 4 * k, o[k] + 35.0f * f[k]);
    }
    memory.write<float>(from + 12, 1.0f);
    memory.write<float>(direction + 12, 0.0f);
    memory.write<float>(end + 12, 1.0f);
    const KeepCollision keep(mod, memory);
    if (!keep.ok()) return 0;
    // The classes the beam passes through, their collision set aside for the search (as the game does).
    constexpr std::int16_t kPassed[] = {0x1146, 0x1185, 0x119B, 0x11A4, 0x1204, 0x11FC, 0x120C, 0x1135, 0x1148};
    std::vector<std::pair<gaddr, gaddr>> set_aside;
    for (const gaddr m : moby_table(mod, memory)) {
        if (set_aside.size() >= 64) break;
        const std::int16_t cls = memory.read<std::int16_t>(m + kMobyClass);
        if (std::find(std::begin(kPassed), std::end(kPassed), cls) == std::end(kPassed)) continue;
        const gaddr coll = memory.read<gaddr>(m + 0x98);
        if (coll == 0) continue;
        set_aside.emplace_back(m + 0x98, coll);
        memory.write<gaddr>(m + 0x98, 0);
    }
    const gaddr lock = memory.read<gaddr>(kHeroLockTarget);
    memory.write<gaddr>(kHeroLockTarget, 0);
    constexpr float kCone = 0.2617994f, kConeFirst = 0.0872665f, kWideFirst = 0.1047198f;
    constexpr float kNearPitch = 0.7853982f, kNearYaw = 0.6108652f;
    gaddr t = receiver_bot(memory, search(from, direction, 0, first_person ? kConeFirst : kCone, first_person ? kWideFirst : kCone,
                                          35.0f, kNearPitch, kNearYaw));
    memory.write<gaddr>(kHeroLockTarget, lock);
    if (t == 0 && line(from, end, 0, actor, 0) != 0) {
        t = receiver_bot(memory, memory.read<gaddr>(collision_block(mod, memory) + 0x18));
    }
    for (const auto& [at, coll] : set_aside) memory.write<gaddr>(at, coll);
    if (t == 0) return 0;
    const float dx = memory.read<float>(t + 0x10) - o[0], dy = memory.read<float>(t + 0x14) - o[1];
    const float d = std::sqrt(dx * dx + dy * dy);
    const float reach = memory.read<float>(memory.read<gaddr>(t + kMobyVars) + 0x3E4);
    return std::isfinite(d) && d <= 35.0f && (reach == 0.0f || d < reach) ? t : 0;
}

// The gadget's own vars (those of the moby in his hand), or 0.
gaddr hand_vars(const openrac::Memory& memory) {
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    const gaddr pv = in_ram(hand) ? memory.read<gaddr>(hand + kMobyVars) : 0;
    return in_ram(pv) ? pv : 0;
}

// The target as the gadget in his hand has it (the Thermanator's grid, the Hypnomatic's bot).
gaddr hand_target(const openrac::Memory& memory, Gadget g, bool* frozen = nullptr) {
    const gaddr pv = hand_vars(memory);
    if (pv == 0) return 0;
    if (g == Gadget::Thermanator) return memory.read<std::int32_t>(pv + 0x40) != 0 ? freeze_grid(memory, memory.read<gaddr>(pv + 0x54), frozen) : 0;
    if (g == Gadget::Hypnomatic) return receiver_bot(memory, memory.read<gaddr>(pv));
    return 0;
}

// The item in his hand, live (in mode 2), or 0.
int hand_item(const openrac::Memory& memory) {
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    if (!in_ram(hand) || memory.read<std::int32_t>(kHeroHandMode) != 2) return 0;
    return memory.read<std::int32_t>(kHeroItem);
}

// The gadget in his hand, ready for Circle.
bool gadget_in_hand(const openrac::Memory& memory, Gadget g) {
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    return hand_item(memory) == gadget_info(g).item && memory.read<std::uint32_t>(kHeroHandButton) == strafe::kCircle
        && memory.read<std::int16_t>(hand + kMobyClass) == gadget_info(g).hand;
}

// The state of the moby in his hand (the Dynamo's and the Tractor Beam's: 1 ready), 0 for none.
std::uint8_t hand_state(const openrac::Memory& memory) {
    const gaddr hand = memory.read<gaddr>(kHeroHand);
    return in_ram(hand) ? memory.read<std::uint8_t>(hand + 0x20) : 0;
}

// He can take an item in hand now (Joe's can_equip): in play as Ratchet, on foot or hovering (the
// game swings from a hover too), alive, nothing holding his hand or the game's requests.
constexpr std::int32_t kHoverGroup = 5;
bool can_equip(const openrac::Mod& mod, const openrac::Memory& memory) {
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    return mod.play_status().phase == OPENRAC_PLAY_PLAYING && memory.read<gaddr>(kHeroMoby) != 0
        && memory.read<std::int32_t>(kHeroHealth) > 0 && state != 0x31 && state != 0x61
        && memory.read<std::uint8_t>(kHeroForm) == 0 && memory.read<gaddr>(kHeroVehicle) == 0
        && memory.read<std::int32_t>(kPadMode) == 0 && memory.read<std::uint8_t>(kHeroNoUpdate) == 0
        && memory.read<std::uint8_t>(kHeroWrenchForced) == 0 && memory.read<std::uint8_t>(kHeroBlocked) == 0
        && memory.read<std::uint8_t>(kHeroTucked) == 0 && memory.read<std::uint8_t>(kHeroMelee) == 0
        && memory.read<std::uint8_t>(kHeroMelee + 1) == 0 && memory.read<std::uint8_t>(kHeroHandBusy) != 2
        && (foot_group(memory.read<std::int32_t>(kHeroGroup)) || memory.read<std::int32_t>(kHeroGroup) == kHoverGroup);
}

// Each step of an Auto Gadget's use, for the log's debug level.
void auto_log(const std::string& what) {
    s.mod->debug("auto gadget: " + what);
}

void auto_idle() {
    g_auto.phase = AutoPhase::Idle;
    g_auto.ticks = 0;
    g_auto.gadget = Gadget::None;
    g_auto.target = 0;
    g_auto.fire_after = false;
    g_auto.used = false;
    g_auto.saw_robot = false;
}

// The request the mod made, taken back if the game has not taken it yet.
void auto_clear_request(const openrac::Memory& memory) {
    if (g_auto.gadget != Gadget::None && memory.read<std::int32_t>(kHeroRequest) == gadget_info(g_auto.gadget).item) {
        memory.write<std::int32_t>(kHeroRequest, 0);
    }
}

// The player took over (the wrench, the Quick Select): the gadget theirs now, but Circle from the
// wrench draws the weapon they had, not the gadget.
void auto_hand_over(const openrac::Memory& memory, const char* why) {
    auto_clear_request(memory);
    if (g_auto.gadget == Gadget::Tractor) memory.write<gaddr>(kHeroTractorLatch, 0);
    if (memory.read<std::int32_t>(kMenuChoice) == gadget_info(g_auto.gadget).item) {
        memory.write<std::int32_t>(kMenuChoice, g_auto.previous == kWrenchItem ? g_auto.menu_choice : g_auto.previous);
    }
    auto_log(why);
    auto_idle();
}

// Done with the gadget: dropped (the Tractor Beam's hold), and the item before asked back once he is
// free (auto_frame).
void auto_cancel(const openrac::Memory& memory, const char* why) {
    auto_clear_request(memory);
    if (g_auto.gadget == Gadget::Tractor && g_auto.phase == AutoPhase::Active) memory.write<gaddr>(kHeroTractorLatch, 0);
    g_auto.phase = AutoPhase::Canceling;
    g_auto.ticks = 0;
    auto_log(std::string(gadget_info(g_auto.gadget).name) + " done (" + why + ")");
}

// The item before back in hand.
void auto_restore(const openrac::Mod& mod, const openrac::Memory& memory, const char* why) {
    if (!item_owned(mod, memory, g_auto.previous)) {
        auto_log(std::string("the gadget stays (") + why + "; the item before is gone)");
        auto_idle();
        return;
    }
    memory.write<std::int32_t>(kHeroRequest, g_auto.previous);
    g_auto.phase = AutoPhase::Restoring;
    g_auto.ticks = 0;
    auto_log(std::string("item ") + std::to_string(g_auto.previous) + " back (" + why + ")");
}

void set_circle(std::uint8_t* report, int size, bool down) {
    if (size < 2) return;
    report[strafe::kButtonsHigh] = static_cast<std::uint8_t>(down ? (report[strafe::kButtonsHigh] & ~strafe::kCircle)
                                                                  : (report[strafe::kButtonsHigh] | strafe::kCircle));
    if (size > strafe::kCirclePressure) report[strafe::kCirclePressure] = down ? 0xFF : 0;
}

// The Hypnomatic's beam has the bot: its capture timer set, or the bot being taken over (state 7).
bool hypno_capturing(const openrac::Memory& memory, gaddr bot) {
    return memory.read<std::int16_t>(kHeroCaptureTimer) != 0
        || (moby_live(memory, bot) && memory.read<std::int16_t>(bot + kMobyClass) == 0xEE1 && memory.read<std::uint8_t>(bot + 0x20) == 7);
}

// A fresh Fire: the one gadget in the setting with a target, put in hand (with Circle kept from
// the game until it is). Two with targets, or the one already in hand: the game's own Circle.
bool auto_begin(const openrac::Mod& mod, const openrac::Memory& memory, bool jumping) {
    Auto& a = g_auto;
    const int item = hand_item(memory);
    const std::int32_t chosen = memory.read<std::int32_t>(kHeroChosen);
    if (item == 0 || memory.read<std::int32_t>(kHeroRequest) != 0 || (chosen != 0 && chosen != item)
        || memory.read<std::uint8_t>(kHeroItemBusy) != 0 || !item_owned(mod, memory, item)) {
        return false;
    }
    Gadget found = Gadget::None;
    gaddr target = 0;
    bool listed = true;
    int count = 0;
    const auto wanted = [&](Gadget g) { return auto_takes(a.tier, g) && item_owned(mod, memory, gadget_info(g).item); };
    const auto take = [&](Gadget g, gaddr t, bool l) {
        if (gadget_info(g).item == item) count = 99;  // in hand already: the game's
        ++count;
        found = g;
        target = t;
        listed = l;
    };
    if (wanted(Gadget::Swingshot)) {
        if (const SwingPick pick = swing_pick(mod, memory); pick.node != 0) take(Gadget::Swingshot, pick.node, true);
    }
    if (wanted(Gadget::Dynamo)) {
        if (const gaddr t = dynamo_target(mod, memory)) take(Gadget::Dynamo, t, true);
    }
    if (wanted(Gadget::Tractor) && !jumping) {
        const TractorPick pick = tractor_target(mod, memory);
        if (pick.target != 0) take(Gadget::Tractor, pick.target, pick.listed);
    }
    bool frozen = false;
    if (wanted(Gadget::Thermanator)) {
        bool f = false;
        if (const gaddr t = thermanator_target(mod, memory, item == gadget_info(Gadget::Thermanator).item, &f)) {
            take(Gadget::Thermanator, t, true);
            frozen = f;
        }
    }
    if (wanted(Gadget::Hypnomatic)) {
        if (const gaddr t = hypno_target(mod, memory)) take(Gadget::Hypnomatic, t, true);
    }
    if (count != 1) return false;
    a.frozen = frozen;
    a.gadget = found;
    a.target = target;
    a.listed = listed;
    a.previous = item;
    a.menu_choice = memory.read<std::int32_t>(kMenuChoice);
    a.loads = mod.play_status().loads;
    memory.write<std::int32_t>(kHeroRequest, gadget_info(found).item);
    a.phase = AutoPhase::Equipping;
    a.ticks = 0;
    a.swallow = true;
    auto_log(std::string(gadget_info(found).name) + " in hand for a target (item " + std::to_string(item) + " before)");
    return true;
}

// The pad's part (after the player's buttons are mapped: Fire is the game's Circle by then, Jump its
// Cross, Wrench its Square).
// `carried`: Fire down again after a menu, a scene or a body not his, held all along: no press.
void auto_pad(std::uint8_t* report, int size, strafe::Gate gate, bool carried) {
    Auto& a = g_auto;
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    if (mod.play_status().phase == OPENRAC_PLAY_MENU) return;  // (its use goes on after it, and the Fire it took)
    const bool fire = size >= 2 && strafe::held(report[strafe::kButtonsHigh], strafe::kCircle);
    const bool fresh = fire && !a.fire_was && !carried;
    a.fire_was = fire;
    if (!fire) a.swallow = false;
    if (!a.others_checked && others().known) {
        a.others_checked = true;
        a.deferred = others().auto_gadgets;
        if (a.deferred) mod.info("auto gadget: Joebannerlord's Auto Gadgets is loaded: ours is off, so the two never both switch");
    }
    if (!auto_on(a.tier) || a.deferred || gate == strafe::Gate::Off) {
        const bool capturing = a.gadget == Gadget::Hypnomatic && hypno_capturing(memory, a.target);
        if (!capturing && (a.phase == AutoPhase::Equipping || a.phase == AutoPhase::Replay || a.phase == AutoPhase::Active)) {
            auto_cancel(memory, "a menu or a scene");
        }
        return;
    }
    const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
    const bool jumping = (size >= 2 && strafe::held(report[strafe::kButtonsHigh], strafe::kCross)) || group == 2 || group == 4;
    // The wrench: the game puts it in hand for Square; the gadget is let go.
    if (a.phase != AutoPhase::Idle && a.phase != AutoPhase::Capture && size >= 2 && strafe::held(report[strafe::kButtonsHigh], strafe::kSquare)) {
        auto_hand_over(memory, "the wrench");
        a.swallow = false;
        return;
    }
    const Gadget g = a.gadget;
    switch (a.phase) {
        case AutoPhase::Idle:
            if (fresh && can_equip(mod, memory) && auto_begin(mod, memory, jumping)) {
                set_circle(report, size, false);
            }
            break;
        case AutoPhase::Equipping: {
            // Circle up until it is in hand and ready; then pressed once (a fresh press for the game).
            set_circle(report, size, false);
            const bool hold = g != Gadget::Swingshot && g != Gadget::Dynamo;
            if (!can_equip(mod, memory) || !item_owned(mod, memory, gadget_info(g).item) || (hold && !fire)
                || (g == Gadget::Tractor && jumping)) {
                auto_cancel(memory, "let go before it was ready");
                break;
            }
            if (g == Gadget::Dynamo) {
                // The game's search again: another socket now is the one the press will switch on, as with the Dynamo
                // in hand already (as the Swingshot's node is taken again). Taken for a target gone, the wrench at
                // Joba's two sockets side by side came back with nothing done: the game's camera, still easing its
                // tilt there, brought the nearer one into the search's view as the wrench was put away.
                const gaddr now = dynamo_target(mod, memory);
                if (now == 0) {
                    auto_cancel(memory, "its target gone");
                    break;
                }
                a.target = now;
            }
            if (g == Gadget::Tractor) {
                const TractorPick pick = tractor_target(mod, memory);
                if (pick.target != a.target) {
                    auto_cancel(memory, "its target gone");
                    break;
                }
                a.listed = pick.listed;
            }
            const bool in_hand = gadget_in_hand(memory, g);
            if (g == Gadget::Thermanator) {
                // Its arc from his hand: until the Thermanator is in it, from whatever the hand holds or held (the
                // wrench's lands elsewhere), and in its first ticks there from a muzzle not yet raised. So followed, the
                // game's own target once it has one (as the Dynamo's socket is), and given up only where the gadget, all
                // the way up, has none. (Taken for a target gone, the wrench at Notak's pools came back six ticks on with
                // nothing done.) The wait is in ticks of the hand's own count, unscaled: the raise takes as many ticks on
                // a 50 Hz disc as on a 60 Hz one. (Scaled to 12 on PAL, it gave up at Notak's pool one press in eight
                // with the game's target a tick away, at 13, 2026-12-19.)
                bool f = false;
                const gaddr game = in_hand ? hand_target(memory, g, &f) : 0;
                const gaddr now = game != 0 ? game : in_hand ? 0 : thermanator_target(mod, memory, false, &f);
                if (now != 0) {
                    a.target = now;
                    a.frozen = f;
                } else if (in_hand && hand_state(memory) == 2 && memory.read<std::int32_t>(kHeroHandAge) >= kThermanatorUp) {
                    auto_cancel(memory, "its target gone");
                    break;
                }
            }
            if (g == Gadget::Hypnomatic && hypno_target(mod, memory) != a.target) {
                auto_cancel(memory, "its target gone");
                break;
            }
            bool gadget_ready = true;
            if (g == Gadget::Dynamo || g == Gadget::Tractor) gadget_ready = hand_state(memory) == 1;
            if (g == Gadget::Thermanator) {
                bool f = false;
                gadget_ready = hand_state(memory) == 2 && hand_target(memory, g, &f) == a.target && f == a.frozen;
            }
            if (g == Gadget::Hypnomatic) {
                gadget_ready = memory.read<std::int32_t>(kHeroHandAge) >= 16 && hand_target(memory, g) == a.target && hypno_footing(memory);
            }
            const bool ready = in_hand && memory.read<std::int32_t>(kHeroRequest) == 0 && a.listed && gadget_ready
                && (memory.read<std::uint32_t>(kPadHeld) & strafe::kCircle) == 0;
            if (!ready) break;
            if (g == Gadget::Swingshot) {
                // The node again (the camera may have moved on to another), and him turned to it.
                const SwingPick pick = swing_pick(mod, memory);
                if (pick.node == 0) {
                    auto_cancel(memory, "its target gone");
                    break;
                }
                a.target = pick.node;
                face_node(memory, pick.yaw);
            }
            set_circle(report, size, true);
            // The Dynamo fires once; the others hold on while Fire does.
            a.swallow = g == Gadget::Dynamo && fire;
            auto_log(std::string(gadget_info(g).name) + " ready after " + std::to_string(a.ticks) + " ticks: pressed");
            a.phase = AutoPhase::Replay;
            a.ticks = 0;
            return;
        }
        case AutoPhase::Active:
            if (g == Gadget::Swingshot) {
                // A new press, not swinging: him turned to the node the camera looks at; with none,
                // the weapon back, and fired.
                if (fresh && group != 13 && group != 14 && group != 33 && memory.read<std::uint8_t>(kHeroBlocked) == 0) {
                    if (const SwingPick pick = swing_pick(mod, memory); pick.node != 0) {
                        face_node(memory, pick.yaw);
                    } else if (memory.read<std::int32_t>(kHeroState) != 1 && memory.read<std::int32_t>(kHeroState) != 0x1D) {
                        set_circle(report, size, false);
                        a.fire_after = true;
                        auto_restore(mod, memory, "Fire with no target");
                    }
                }
            } else if (g == Gadget::Tractor && !fire) {
                // Held while Fire is, jumps too: the hold is the game's (lost: auto_frame).
                auto_cancel(memory, "Fire let go");  // dropped
            } else if (g == Gadget::Thermanator || g == Gadget::Hypnomatic) {
                // Held while Fire is and on the same target (a frozen pool thawing is a new one).
                bool f = false;
                const gaddr now = hand_target(memory, g, &f);
                const bool capturing = g == Gadget::Hypnomatic && hypno_capturing(memory, a.target);
                if (!capturing && (!fire || now != a.target || f != a.frozen
                                   || (g == Gadget::Hypnomatic && hypno_target(mod, memory) != a.target))) {
                    auto_cancel(memory, !fire ? "Fire let go" : "its target gone");
                    if (fire) a.swallow = true;
                }
            }
            break;
        case AutoPhase::Canceling:
            // The Thermanator, still out after a freeze: Fire at a target resumes it.
            if (g == Gadget::Thermanator && a.used && fresh && gadget_in_hand(memory, g) && memory.read<std::int32_t>(kHeroRequest) == 0
                && (memory.read<std::uint32_t>(kPadHeld) & strafe::kCircle) == 0) {
                bool f = false;
                const gaddr t = thermanator_target(mod, memory, true, &f);
                bool hf = false;
                if (t != 0 && hand_state(memory) == 2 && hand_target(memory, g, &hf) == t && hf == f) {
                    a.target = t;
                    a.frozen = f;
                    a.swallow = false;
                    set_circle(report, size, true);
                    auto_log("Thermanator again: pressed");
                    a.phase = AutoPhase::Replay;
                    a.ticks = 0;
                    return;
                }
            }
            break;
        case AutoPhase::Restoring:
            // Fire held through the swap: kept from the game until the weapon is in hand, then given
            // to it as a new press (the weapon fires).
            if (a.fire_after) set_circle(report, size, false);
            break;
        case AutoPhase::Replay:
        case AutoPhase::Capture:
            break;
    }
    if (a.swallow) set_circle(report, size, false);
}

// The frame's part: the gadget's use seen, put away, the restore seen through, the player's own
// choices kept.
void auto_frame() {
    Auto& a = g_auto;
    if (a.phase == AutoPhase::Idle || s.stopped) return;  // (paused, its waits wait too)
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const auto status = mod.play_status();
    if (status.phase == OPENRAC_PLAY_PLAYING) ++a.ticks;
    const std::int32_t state = memory.read<std::int32_t>(kHeroState);
    const Gadget g = a.gadget;
    const std::uint8_t form = memory.read<std::uint8_t>(kHeroForm);
    if (status.loads != a.loads) {
        auto_clear_request(memory);
        auto_log("given up (a new level)");
        auto_idle();
        return;
    }
    // The Hypnomatic's capture: the robot's control (form 4) and the way back are the game's.
    if (g == Gadget::Hypnomatic && (a.phase == AutoPhase::Replay || a.phase == AutoPhase::Active || a.phase == AutoPhase::Capture)
        && (form == kRobotForm || hypno_capturing(memory, a.target))) {
        if (a.phase != AutoPhase::Capture) {
            a.phase = AutoPhase::Capture;
            a.ticks = 0;
            a.swallow = false;
            auto_log("Hypnomatic: the robot taken");
        }
        a.saw_robot = a.saw_robot || form == kRobotForm;
        // (A weapon the player asks for meanwhile is the one given back after.)
        if (const std::int32_t asked = memory.read<std::int32_t>(kHeroRequest); is_weapon(asked) && !used_as_chosen(asked)) a.previous = asked;
        if (!a.saw_robot && a.ticks > kCaptureTicks) {
            auto_log("Hypnomatic: no robot came");
            auto_idle();
        }
        return;
    }
    // (After a capture the health is the robot's until Ratchet is back.)
    if (!a.saw_robot && (memory.read<std::int32_t>(kHeroHealth) <= 0 || state == 0x31 || state == 0x61)) {
        auto_clear_request(memory);
        auto_log("given up (he died)");
        auto_idle();
        return;
    }
    const int gitem = gadget_info(g).item;
    const int item = hand_item(memory);
    const std::int32_t request = memory.read<std::int32_t>(kHeroRequest);
    if (a.phase == AutoPhase::Capture) {
        if (form != 0) return;
        auto_cancel(memory, "Ratchet back");
    }
    // The player chose an item of their own (the Quick Select, the wrench): theirs. The wrench the
    // game puts in his hand itself is the game's: after a capture, and while it forces it (a double
    // jump or a ledge, +0x22B7; it puts the gadget back after).
    const bool game_wrench = (item == kWrenchItem || request == kWrenchItem)
        && (a.saw_robot || memory.read<std::uint8_t>(kHeroWrenchForced) != 0);
    if (!game_wrench && ((item != 0 && item != gitem && item != a.previous) || (request != 0 && !used_as_chosen(request) && request != gitem && request != a.previous))) {
        auto_hand_over(memory, "the player's own choice");
        return;
    }
    switch (a.phase) {
        case AutoPhase::Equipping:
            if (a.ticks > kAutoTimeout) auto_cancel(memory, "the game did not put it in hand");
            break;
        case AutoPhase::Replay: {
            // The press taken: the Swingshot fired (its states), the Dynamo fired (2..4), the Tractor
            // Beam holding its target.
            const gaddr pv = hand_vars(memory);
            const std::int32_t state_now = memory.read<std::int32_t>(kHeroState);
            const bool used = (g == Gadget::Swingshot && (state_now == 0x23 || state_now == 0x2B || state_now == 0x8A))
                || (g == Gadget::Dynamo && hand_state(memory) >= 2 && hand_state(memory) <= 4)
                || (g == Gadget::Tractor && memory.read<gaddr>(kHeroTractorLatch) != 0)
                || (g == Gadget::Thermanator && hand_state(memory) == 3)
                || (g == Gadget::Hypnomatic && pv != 0 && memory.read<std::int32_t>(pv + 0x48) != 0);
            if (used) {
                a.used = a.used || g == Gadget::Thermanator;
                a.phase = AutoPhase::Active;
                a.ticks = 0;
                a.rest = 0;
            } else if (g != Gadget::Swingshot || a.ticks > 4) {
                auto_cancel(memory, "the game did not take the press");
            }
            break;
        }
        case AutoPhase::Active:
            // The item before back in hand, by the player's own choice (the Quick Select; a wrench
            // throw from a gadget the wrench was put away for): nothing left to give back.
            if (item == a.previous && request == 0 && !game_wrench) {
                auto_hand_over(memory, "the item before chosen");
                break;
            }
            if (item != gitem) break;
            if (g == Gadget::Swingshot) {
                const std::int32_t group = memory.read<std::int32_t>(kHeroGroup);
                a.rest = (group == 0 || group == 1) && !a.fire_was && memory.read<std::uint8_t>(kHeroBlocked) == 0 ? a.rest + 1 : 0;
                if (a.rest >= ticks_for(kSwingRest) && can_equip(mod, memory)) {
                    if (swing_pick(mod, memory).node == 0) auto_restore(mod, memory, "no target near");
                    else a.rest = 0;
                }
            } else if (g == Gadget::Dynamo && hand_state(memory) <= 1) {
                auto_cancel(memory, "fired");
            } else if (g == Gadget::Tractor && memory.read<gaddr>(kHeroTractorLatch) != a.target) {
                auto_cancel(memory, "its hold lost");
                if (a.fire_was) a.swallow = true;  // the weapon back without firing, until Fire is let go
            }
            break;
        case AutoPhase::Canceling: {
            if (item == a.previous && request == 0) {
                // The item before in hand already: the gadget never in his, or taken back by the game itself (in the
                // water it hands him the wrench, the ice thawed under him). Circle from the wrench draws what it did
                // before, not the gadget, which the game made its choice as it came out.
                auto_hand_over(memory, "the item before back");
                break;
            }
            if (!can_equip(mod, memory)) break;
            if (item != gitem && !(a.saw_robot && item == kWrenchItem)) {
                if (item != 0) {
                    auto_idle();  // something else in hand: left as it is
                } else if (a.ticks >= 8 && memory.read<std::int32_t>(kHeroChosen) == gitem) {
                    auto_restore(mod, memory, "the gadget never came");
                } else if (a.ticks > kAutoTimeout) {
                    auto_idle();
                }
                break;
            }
            bool at_rest = true;
            if (g == Gadget::Dynamo) at_rest = hand_state(memory) <= 1;
            if (g == Gadget::Tractor) at_rest = (hand_state(memory) <= 1 && memory.read<gaddr>(kHeroTractorLatch) == 0) || a.ticks >= 8;
            if (g == Gadget::Thermanator) at_rest = hand_state(memory) <= 2 && (!a.used || a.ticks >= ticks_for(kMeterTicks));
            if (g == Gadget::Hypnomatic) at_rest = memory.read<std::uint8_t>(kHeroItemBusy) == 0 && a.ticks >= 3;
            if (at_rest) auto_restore(mod, memory, "done");
            break;
        }
        case AutoPhase::Restoring:
            if (item == a.previous && request == 0) {
                if (a.previous == kWrenchItem) memory.write<std::int32_t>(kMenuChoice, a.menu_choice);
                auto_log("restored after " + std::to_string(a.ticks) + " ticks");
                auto_idle();
            } else if (a.ticks > kAutoTimeout) {
                if (request == a.previous) memory.write<std::int32_t>(kHeroRequest, 0);
                auto_log("the item before did not come back");
                auto_idle();
            } else if (request == 0 && item == gitem && can_equip(mod, memory)) {
                memory.write<std::int32_t>(kHeroRequest, a.previous);  // the game let it go: again
            }
            break;
        case AutoPhase::Idle:
        case AutoPhase::Capture:
            break;
    }
}

// ---------------------------------------------------------------------------------------------
// D-Pad: the gadgets on the d-pad
// ---------------------------------------------------------------------------------------------
//
// The Gadgets setting's D-Pad: none equips itself; on foot in play the d-pad is the gadgets' (the
// game sees it up: it walks him otherwise), Up the Dynamo, Right the Tractor Beam, Down the
// Swingshot, Left the Thermanator. A fresh press asks for its gadget; pressed with that gadget in
// hand (or asked for), the weapon or wrench he held last comes back, not a gadget before it
// (strafe::dpad_item). Asked for as Auto Gadgets asks (kHeroRequest), and as it does, the wrench's
// menu choice (what Fire draws from it) put back once the gadgets are put away.

constexpr Gadget kDpadGadgets[4] = {Gadget::Dynamo, Gadget::Tractor, Gadget::Swingshot, Gadget::Thermanator};

struct DpadGadgets {
    strafe::DpadPresses presses;
    int last = 0;                  // the weapon or wrench last live in his hand
    int asked = 0;                 // the gadget the d-pad put in hand last (0 none, or put away)
    bool came = false;             // ... seen in his hand since (or another of the d-pad's)
    int ticks = 0;                 // ... the ticks since it was asked for
    std::int32_t menu_choice = 0;  // the menu's choice before the d-pad's gadgets
};
DpadGadgets g_dpad;

bool dpad_on() { return g_auto.tier == AutoTier::DPad && !g_auto.deferred && !others().auto_gadgets; }

// A report on its way to the game (the player's buttons mapped). `on_foot`: Ratchet in play on foot,
// the pad his (the d-pad then the gadgets'); `taken` the ways that are not (the scope's: pad.ipp).
void dpad_pad(std::uint8_t* report, int size, bool on_foot, std::uint8_t taken) {
    DpadGadgets& d = g_dpad;
    if (!dpad_on()) {
        d.presses.hold_all(report, size);
        d.asked = 0;
        return;
    }
    const openrac::Mod& mod = *s.mod;
    const auto memory = mod.memory();
    const int hand = hand_item(memory);
    const bool armed = hand != 0 && (is_weapon(hand) || hand == kWrenchItem);  // a weapon or the wrench, live
    if (armed) d.last = hand;
    const std::int32_t request = memory.read<std::int32_t>(kHeroRequest);
    if (d.asked != 0) {
        ++d.ticks;
        for (const Gadget g : kDpadGadgets) d.came = d.came || hand == gadget_info(g).item;
    }
    // The gadgets put away (one came, or never will: a weapon or the wrench in hand, nothing asked
    // for): Fire from the wrench draws what it drew before them, not a gadget (nor the wrench, where
    // asking for it put that).
    if (d.asked != 0 && (d.came || d.ticks > 60) && armed && request == 0) {
        const std::int32_t choice = memory.read<std::int32_t>(kMenuChoice);
        bool gadget = choice == kWrenchItem;
        for (const Gadget g : kDpadGadgets) gadget = gadget || choice == gadget_info(g).item;
        if (gadget && choice != d.menu_choice) memory.write<std::int32_t>(kMenuChoice, d.menu_choice);
        d.asked = 0;
    }
    if (!on_foot) {
        d.presses.hold_all(report, size);
        return;
    }
    const int way = d.presses.step(report, size, taken);
    strafe::hide_dpad(report, size);
    if (way < 0) return;
    const GadgetInfo& info = gadget_info(kDpadGadgets[way]);
    // (What he has: asked for, else in hand, else the item the hand holds as it changes.)
    const int now = request != 0 ? request : hand != 0 ? hand : memory.read<std::int32_t>(kHeroItem);
    const int last = d.last != 0 && item_owned(mod, memory, d.last) ? d.last : 0;
    const int want = strafe::dpad_item(info.item, now, last, kWrenchItem);
    if (!item_owned(mod, memory, want) || !can_equip(mod, memory)) {
        auto_log(std::string("d-pad: ") + info.name + (item_owned(mod, memory, want) ? " (he can't take it now)" : " (not owned)"));
        return;
    }
    if (want == info.item) {
        if (d.asked == 0) d.menu_choice = memory.read<std::int32_t>(kMenuChoice), d.came = false;
        d.asked = info.item, d.ticks = 0;
    }
    memory.write<std::int32_t>(kHeroRequest, want);
    auto_log(std::string("d-pad: item ") + std::to_string(want) + (want == info.item ? "" : " back") + " (item " + std::to_string(now) + " before)");
}
