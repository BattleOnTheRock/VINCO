// Uniforms: police, SWAT, navy, coast guard and service looks, and single tactical / police / uniform pieces, on Jason or
// Lucia (2026-12-19). Included by menu.cpp after armour.inc, inside its namespace.
//
// A police officer of the game is a ped model of its own, and its uniform is that model's look. Two ways, both ported
// from Kerosene 0.13.5 (MIT; src/looks.cpp "Wear Their Look", src/wardrobe.cpp "Extra Pieces", data from
// src/wardrobe_catalog.inc), and both checked there in game under larp:
//  1. A whole look of another model on you, who stay Jason or Lucia: the donor model's look N as a MetaPed key, its files
//     asked for, then the game's DirectEquipItem in whole-look mode. The routines (1.0.2.1, first bytes checked):
//       0x000BF810 ModelInfo(key, u32* number, 1)   0x05B56080 DefaultLook(key[12], number, index)
//       0x02778940 OutfitRecord(key) (+0x3D8 stamp)  0x019E4E60 DirectEquipItem(CPed, key, 2, stamp, empty, empty)
//     with armour.inc's resolver, resident check and request. The Protagonist Swap Mod (GPL) found the order of these
//     calls; this is our own code, as Kerosene's is (facts only).
//  2. Single pieces outside the shop catalogue: armour.inc's key builder with the piece's pack, the request, then the
//     script command 0x33E80177B03DA5B6. A piece from an NPC kit is known to the game only while a ped model that wears
//     it is registered: then look 0 of that model is asked for first ("kit pin", Kerosene 0.12) and asked again every
//     3 s while the piece is worn.
// None of this changes the save: the game puts your saved outfit back after a load. "Keep after loads" puts the look
// and the pieces on again then. Take a piece off with 0xD91AA37E72B91618 (ped, item); your own clothes come back at any
// wardrobe, or with "Back to your own look" (your model's look 0).
namespace vhuni {
using vharmour::Key;
constexpr uint64_t kRvaModel = 0x000BF810, kRvaLook = 0x05B56080, kRvaRecord = 0x02778940, kRvaDress = 0x019E4E60;
constexpr uint64_t kTakeOff = 0xD91AA37E72B91618ull;
constexpr uint32_t kFiledOff = 0x21C, kStampOff = 0x3D8, kNoModel = 0x3FFFFF;
constexpr uint8_t kModelSig[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xC9, 0x74, 0x4B, 0x44, 0x8B, 0x15};
constexpr uint8_t kLookSig[] = {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0xCE, 0xC7, 0x41, 0x08, 0x00, 0x00, 0x03, 0xFF};
constexpr uint8_t kRecordSig[] = {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D, 0x74, 0x24, 0x28, 0x48, 0x89, 0xCA};
constexpr uint8_t kDressSig[] = {0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xB4, 0x24, 0xD8, 0x00, 0x00, 0x00};
using ModelFn = uint64_t (*)(uint64_t, uint32_t*, uint8_t);
using LookFn = uint8_t* (*)(uint8_t*, uint32_t, uint32_t);
using RecordFn = uint64_t (*)(const uint8_t*);
using DressFn = uint8_t (*)(uint64_t, const uint8_t*, uint8_t, uint64_t, const vharmour::Delegate*, const vharmour::Delegate*);

struct Donor { int group; const char* label; const char* model; uint64_t key; };
const Donor kDonors[] = {
    {0, "Police, area VB (m)", "s_m_x_vb_policeambient_00", 0x0BAF7D0D002F6FFEull},
    {0, "Police, area VB (f)", "s_f_x_vb_policeambient_00", 0x104FC936332E200Bull},
    {0, "Police, beach patrol (m)", "s_m_x_vb_policebeach_00", 0x5E3EA50245DD7619ull},
    {0, "Police, beach patrol (f)", "s_f_x_vb_policebeach_00", 0xF9F15F93B83EE75Dull},
    {0, "Police, motorbike (m)", "s_m_x_vb_policebike_00", 0x7B01DF1013D9F4D7ull},
    {0, "Police, motorbike (f)", "s_f_x_vb_policebike_00", 0xEF6B3FFB9C2FC569ull},
    {0, "Police, area CA (m)", "s_m_x_ca_policeambient_00", 0x2E713F3A837DDE71ull},
    {0, "Police, area CA (f)", "s_f_x_ca_policeambient_00", 0xED75019EC9F6E151ull},
    {0, "Police, area LX (m)", "s_m_x_lx_policeambient_00", 0x59D92C7037B22B6Bull},
    {0, "Police, area LX (f)", "s_f_x_lx_policeambient_00", 0x04A809E3AC04CBC5ull},
    {0, "Police, area WB (m)", "s_m_x_wb_policeambient_00", 0x0956BA27F24BBCB1ull},
    {0, "Police, area WB (f)", "s_f_x_wb_policeambient_00", 0x2521655E94E6119Full},
    {0, "Police, area PG (m)", "s_m_x_pg_policeambient_00", 0x9A48388B0AD1E29Full},
    {0, "Police, area PG (f)", "s_f_x_pg_policeambient_00", 0x420981563ABB7F00ull},
    {0, "Police, area MC (m)", "s_m_x_mc_policeambient_00", 0xFCD7E3A6DE7A1CA3ull},
    {0, "Police, area KC (m)", "s_m_x_kc_policeambient_00", 0x5F3CE8B799B5FDBDull},
    {0, "Police, area LC (m)", "s_m_x_lc_policeambient_00", 0x95B5EA049863CC93ull},
    {0, "Police, area HA (m)", "s_m_x_ha_policeambient_00", 0xEAF0F93068C22048ull},
    {0, "Police, airport (m)", "s_m_x_vd_policeairport_00", 0x0919D05FDCAF3819ull},
    {0, "Police, airport (f)", "s_f_x_vd_policeairport_00", 0x8D0AB576048238D2ull},
    {0, "Police, helicopter crew (m)", "s_m_x_vc_policehelicopter_00", 0x7D2042290C6283EFull},
    {0, "Police, boat (m)", "s_m_x_vd_policeboat_00", 0x2078E097D8983D22ull},
    {0, "Police, boat (f)", "s_f_x_vd_policeboat_00", 0xBFD119ED676ED92Eull},
    {0, "Police dispatcher (m)", "s_m_x_vb_policedispatch_00", 0x94158A5F6B0C450Aull},
    {1, "SWAT, armoured", "s_m_x_aa_armoredswat_00", 0xE30935864A8FDB5Aull},
    {1, "SWAT, light armour", "s_m_x_aa_lightarmoredswat_00", 0xF3DE794C9BFD8990ull},
    {1, "Tactical unit, heavy (area CA)", "s_m_x_ca_tacticalheavy_00", 0xD40A8807ACD40BB6ull},
    {1, "Tactical unit, light (area CA)", "s_m_x_ca_tacticallight_00", 0xC68476A4C53299DDull},
    {1, "Tactical unit, heavy (airport)", "s_m_x_vd_tacticalheavy_00", 0xBAD2D44A1C5B52FBull},
    {1, "Tactical unit, light (airport)", "s_m_x_vd_policeairporttacticallight_00", 0xA18BA334EBDA2C28ull},
    {1, "Tactical unit, light (area VB)", "s_m_x_vb_tacticallight_00", 0x0C9A8ED76FF8C53Aull},
    {1, "Tactical unit, heavy (area LX)", "s_m_x_lx_tacticalheavy_00", 0xAC206F21E169C079ull},
    {2, "Navy, combat", "s_m_x_aa_navycombat_00", 0x3FDCA8BFD9F800AEull},
    {2, "Navy, casual", "s_m_x_aa_navycasual_00", 0x4A7B7AF98F05BE42ull},
    {2, "Navy, pilot", "s_m_x_aa_navypilot_00", 0x6CDD53B4F85A54FCull},
    {2, "Navy, dress uniform", "s_m_x_kl_navydressuniform_00", 0x259E5332EA9FC78Aull},
    {2, "Coast Guard (m)", "s_m_x_aa_coastguard_00", 0x7C1609848CA49D85ull},
    {2, "Coast Guard (f)", "s_f_x_aa_coastguard_00", 0x12CD96FF8452592Aull},
    {2, "Coast Guard, tactical heavy", "s_m_x_aa_coastguardtacticalheavy_00", 0xBE4BEFBBA7BE8A4Dull},
    {2, "Coast Guard, tactical light", "s_m_x_aa_coastguardtacticallight_00", 0x7836282484C64B0Bull},
    {2, "Elite Coast Guard", "s_m_x_aa_elitecoastguard_00", 0xEE7356B24682FB94ull},
    {2, "Elite Coast Guard, heavy", "s_m_x_aa_elitecoastguardheavy_00", 0x9840711075AE2DD8ull},
    {3, "Firefighter (m)", "s_m_x_vd_firefighteruniform_00", 0x49CBEA11ECC603FCull},
    {3, "Firefighter (f)", "s_f_x_vd_firefighteruniform_00", 0x186203F95F2451F4ull},
    {3, "Park ranger (m)", "s_m_x_aa_parkranger_00", 0xA5624D7F943BF2D0ull},
    {3, "Park ranger (f)", "s_f_x_aa_parkranger_00", 0x9B6F23983ACBEF8Aull},
    {3, "Security guard (m)", "s_m_x_aa_securityguard_00", 0x0F020235CF8C75C3ull},
    {3, "Security guard (f)", "s_f_x_aa_securityguard_00", 0x15F5FCD02A72293Bull},
    {3, "Prison guard (m)", "s_m_x_aa_securityguardprison_00", 0x578E3969C3F1BC3Aull},
    {3, "Bank guard (m)", "s_m_x_aa_securityguardbank_00", 0x7A0560E1931C1ECEull},
};
constexpr int kDonorCount = static_cast<int>(sizeof(kDonors) / sizeof(kDonors[0]));
// {group (1 tactical & military, 2 police & security, 4 uniforms & workwear), gender (1 men, 2 women), category, name,
//  item, pack (0 = default), kit pin models (0 = a catalogue or kit-table piece, no pin needed)}
struct Piece { int group, gender; const char* cat; const char* name; uint32_t item, pack; uint64_t pin[2]; };
const Piece kPieces[] = {
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 1)", 0x55361623u, 0x44E21C90u, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 2)", 0xC51820D3u, 0x005E8714u, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 3)", 0xC51820D3u, 0x13A5C63Bu, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 4)", 0xC51820D3u, 0x5434D954u, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 5)", 0xC51820D3u, 0xAD090F85u, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Base Torso Armor 1 (style 6)", 0xC51820D3u, 0xDCED3F1Eu, {0x7A5E3452189C86D4ull, 0x9B8F59E159D086E2ull}},
    {1, 1, "Body Armor", "Body Armor (Black #2)", 0x2A434C52u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Black)", 0x63EEBFA8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Brown #2)", 0xA51741F8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Brown Camo #2)", 0x92501C6Au, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Brown Camo)", 0x3CB0712Cu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Brown)", 0xCF6B169Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Earthy Green #2)", 0x03FC7FC1u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Body Armor (Earthy Green)", 0xE11D3A03u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "Military Torso Armor 1 (style 1)", 0x45BE4A85u, 0x5921D4BEu, {0x45C68EFF553E0E5Bull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "Military Torso Armor 1 (style 2)", 0x6A2F99FEu, 0x44E21C90u, {0x052C28DD4E645BE0ull, 0x344FA2B9A6AEA164ull}},
    {1, 1, "Body Armor", "Military Torso Armor 1 (style 3)", 0xEE68E407u, 0x5921D4BEu, {0x45C68EFF553E0E5Bull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "Military Torso Armor 1 (style 4)", 0xEE68E407u, 0xEACFBA90u, {0x45C68EFF553E0E5Bull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "Military Torso Armor 1 (style 5)", 0xFC1A65C3u, 0xEACFBA90u, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {1, 1, "Body Armor", "SWAT Arm Armor 1", 0x7334EEBCu, 0x44E21C90u, {0x604BDCAD272422B4ull, 0xA818DEF90575E389ull}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 1)", 0x706B681Au, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 2)", 0xC54160CAu, 0xA2061B13u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 3)", 0x706B681Au, 0x13627DC6u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 4)", 0x706B681Au, 0xF4FA40F6u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 5)", 0x706B681Au, 0xFA6FCBE5u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Armor Loadout 2 (style 6)", 0x706B681Au, 0x07B2E66Bu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Leg Armor 1 (style 1)", 0x5FE87967u, 0x44E21C90u, {0x604BDCAD272422B4ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Leg Armor 1 (style 2)", 0x5FE87967u, 0x11B9F9ABu, {0x604BDCAD272422B4ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Leg Armor 1 (style 3)", 0x5FE87967u, 0xE5B8A1A9u, {0x604BDCAD272422B4ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 1)", 0x114D08BCu, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 2)", 0x63E05668u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 3)", 0xE3B5BBC2u, 0xE5B8A1A9u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 4)", 0x63E05668u, 0xE5B8A1A9u, {0x326D9D8326B0AAB7ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 5)", 0x63E05668u, 0xD74F04D6u, {0x326D9D8326B0AAB7ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 6)", 0xE3B5BBC2u, 0xD74F04D6u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 7)", 0xE3B5BBC2u, 0x11B9F9ABu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Body Armor", "SWAT Torso Armor 1 (style 8)", 0x63E05668u, 0x11B9F9ABu, {0x326D9D8326B0AAB7ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 1)", 0x5599FB5Bu, 0x5434D954u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 2)", 0x5599FB5Bu, 0xAD090F85u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 3)", 0x5599FB5Bu, 0x005E8714u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 4)", 0x89C2DF2Bu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 5)", 0x31BA4B84u, 0x005E8714u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 6)", 0x31BA4B84u, 0x13A5C63Bu, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 7)", 0x31BA4B84u, 0x5434D954u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 8)", 0x31BA4B84u, 0xAD090F85u, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Body Armor", "SWAT Torso Armor 2 (style 9)", 0x31BA4B84u, 0xDCED3F1Eu, {0x25AAF93C4A9F21E7ull, 0x45C68EFF553E0E5Bull}},
    {1, 1, "Glasses", "Tactical Goggles 2 (style 1)", 0xDF0D77D1u, 0x44E21C90u, {0x13CF8DD2D23DE0C4ull, 0xD3993191EAB01790ull}},
    {1, 1, "Glasses", "Tactical Goggles 2 (style 2)", 0x7F8BAD61u, 0x07B2E66Bu, {0x13CF8DD2D23DE0C4ull, 0xD3993191EAB01790ull}},
    {1, 1, "Glasses", "Tactical Goggles 2 (style 3)", 0xDF0D77D1u, 0xF4FA40F6u, {0x13CF8DD2D23DE0C4ull, 0xD3993191EAB01790ull}},
    {1, 1, "Glasses", "Tactical Goggles 2 (style 4)", 0xDF0D77D1u, 0xFA6FCBE5u, {0x13CF8DD2D23DE0C4ull, 0xD3993191EAB01790ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 1)", 0x6798C8E9u, 0xC8773C72u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 2)", 0x6798C8E9u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 3)", 0x3334CCC7u, 0x4C281F72u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 4)", 0x6798C8E9u, 0x502846FFu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 5)", 0x6798C8E9u, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 6)", 0x6798C8E9u, 0x844B8C92u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 7)", 0x6798C8E9u, 0xB8CCC339u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 1 (style 8)", 0x3334CCC7u, 0xC8773C72u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Gloves", "Tactical Gloves 2 (style 1)", 0x48A08151u, 0x4C281F72u, {0x70B312E416B5E7CAull, 0xA818DEF90575E389ull}},
    {1, 1, "Gloves", "Tactical Gloves 2 (style 2)", 0x09C7E16Eu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Gloves", "Tactical Gloves 2 (style 3)", 0x09C7E16Eu, 0xB8CCC339u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Gloves", "Tactical Gloves 2 (style 4)", 0x09C7E16Eu, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Hats & Caps", "Army Cap (Black)", 0x2900AE77u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Hats & Caps", "Army Cap (Earthy Camo)", 0x95440700u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Hats & Caps", "Army Cap (Earthy Green)", 0xBE055882u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Hats & Caps", "Army Cap 1 (style 1)", 0x26B9D5F5u, 0x1465A09Bu, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {1, 1, "Hats & Caps", "Army Cap 1 (style 2)", 0x26B9D5F5u, 0xE8CDDF6Bu, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {1, 1, "Hats & Caps", "Army Cap 1 (style 3)", 0x94A8A921u, 0x1465A09Bu, {0x840523A8D5E06B7Full, 0xF409F72CEE49EDE6ull}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 1)", 0x4E4382A5u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 2)", 0x978051C5u, 0x44E21C90u, {0x5E5B9BF64BCAB95Cull, 0x0000000000000000ull}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 3)", 0xDC99F6E8u, 0xAC77EA31u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 4)", 0x4E4382A5u, 0x673DDFC2u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 5)", 0x4E4382A5u, 0x9E0D4D5Cu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 6)", 0x4E4382A5u, 0x79928467u, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 7)", 0x4E4382A5u, 0x8792206Eu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 8)", 0x4E4382A5u, 0x87C420CAu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 1 (style 9)", 0x4E4382A5u, 0x758C7C5Fu, {0x326D9D8326B0AAB7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Helmets", "Tactical Helmet 2 (style 1)", 0xC0516C70u, 0x44E21C90u, {0xA3548FCF514AF533ull, 0x0000000000000000ull}},
    {1, 1, "Helmets", "Tactical Helmet 2 (style 2)", 0xE8DD14FFu, 0x44E21C90u, {0xA3548FCF514AF533ull, 0x0000000000000000ull}},
    {1, 1, "Helmets", "Tactical Helmet 3", 0xF481ADC2u, 0x44E21C90u, {0x01040332D54A61E7ull, 0x43AAF17438E2447Full}},
    {1, 1, "Jackets & Coats", "US Army Jacket (Worn Beige)", 0xF207AA60u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (Black Rib Knit)", 0xE05B6C78u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (Blood Red Skull Stack)", 0xAAC3D157u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (Gray Heather Melange)", 0xE8317C28u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (LMAO Graffiti)", 0x3D3E0B99u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (Navy Barbed Wire)", 0x6EBE21F1u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "1 Hole Ski Mask (Paisley Pattern)", 0x1BCDE244u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "3 Hole Ski Mask (Green Gun Pattern)", 0xFF542E8Du, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "3 Hole Ski Mask (Mint)", 0x4615BC13u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "3 Hole Ski Mask (Navy Gun Pattern)", 0xEE948D0Eu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "3 Hole Ski Mask (Red Gun Pattern)", 0x1113520Bu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Ahol Ski Mask (Black & Lime)", 0xEFA389F0u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Bigness Ski Mask (Navy & Green Tiger Camo)", 0xBAE12188u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Full Respirator (Black)", 0x0703D646u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Hoxxoh Ski Mask (Black & White)", 0xBD62256Eu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Marcus Blake Ski Mask (Blue & Purple Geometric)", 0xE5ED7680u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Marcus Blake Ski Mask (White & Black Geometric)", 0xB9371D14u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 1 (style 1)", 0xD399C393u, 0x44E21C90u, {0x78D1E25F1C82B437ull, 0xDBFC2460814DC9DAull}},
    {1, 1, "Masks", "Tactical Mask 1 (style 2)", 0xD399C393u, 0x6290E5C1u, {0x78D1E25F1C82B437ull, 0xDBFC2460814DC9DAull}},
    {1, 1, "Masks", "Tactical Mask 1 (style 3)", 0x6E69EBEBu, 0xFF3873C5u, {0x78D1E25F1C82B437ull, 0xDBFC2460814DC9DAull}},
    {1, 1, "Masks", "Tactical Mask 2 (style 1)", 0x0E65362Bu, 0x44E21C90u, {0x682F75490EDA43FBull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 2 (style 2)", 0xDDDB9179u, 0x44E21C90u, {0x682F75490EDA43FBull, 0x840523A8D5E06B7Full}},
    {1, 1, "Masks", "Tactical Mask 2 (style 3)", 0xDDDB9179u, 0x6290E5C1u, {0x682F75490EDA43FBull, 0x840523A8D5E06B7Full}},
    {1, 1, "Masks", "Tactical Mask 2 (style 4)", 0x6E843A09u, 0xFF3873C5u, {0x682F75490EDA43FBull, 0x840523A8D5E06B7Full}},
    {1, 1, "Masks", "Tactical Mask 3 (style 1)", 0x2523A008u, 0x44E21C90u, {0xF696E2E66386F821ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 3 (style 2)", 0xCDC9FAFAu, 0x44E21C90u, {0xF696E2E66386F821ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 4", 0x940B7DDAu, 0x44E21C90u, {0x187350F4DDBBC634ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 5 (style 1)", 0x4AB96B33u, 0x44E21C90u, {0x70B312E416B5E7CAull, 0x7C560DE7DD8B77C6ull}},
    {1, 1, "Masks", "Tactical Mask 5 (style 2)", 0xE059150Fu, 0x44E21C90u, {0x70B312E416B5E7CAull, 0x7C560DE7DD8B77C6ull}},
    {1, 1, "Masks", "Tactical Mask 5 (style 3)", 0x5659A4CFu, 0x44E21C90u, {0x187350F4DDBBC634ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 5 (style 4)", 0x87FE65DFu, 0x44E21C90u, {0x73025B7E642273F3ull, 0x0000000000000000ull}},
    {1, 1, "Masks", "Tactical Mask 6 (big body)", 0xFCB11AAAu, 0x44E21C90u, {0x7C560DE7DD8B77C6ull, 0x0000000000000000ull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 1)", 0x90DB9E48u, 0x5A6DA071u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 2)", 0x90DB9E48u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 3)", 0xB096117Du, 0x07B2E66Bu, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 4)", 0xB096117Du, 0x5A6DA071u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 5)", 0x90DB9E48u, 0xF4FA40F6u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 6)", 0x90DB9E48u, 0x13627DC6u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 1 (style 7)", 0x90DB9E48u, 0xFA6FCBE5u, {0x25AAF93C4A9F21E7ull, 0x3579E24182108F8Cull}},
    {1, 1, "Other", "Military Belt Gear 2 (big body)", 0x7EC93BC7u, 0x44E21C90u, {0x0E60896E7DE02D39ull, 0x0000000000000000ull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 1)", 0x54C397B0u, 0x44E21C90u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 2)", 0xD7C598C2u, 0x44E21C90u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 3)", 0xD7C598C2u, 0x07B2E66Bu, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 4)", 0xD7C598C2u, 0x12530C0Eu, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 5)", 0xD7C598C2u, 0xF4FA40F6u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 6)", 0xE3EDF7CEu, 0xFA6FCBE5u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 7)", 0x54C397B0u, 0xFA6FCBE5u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 8)", 0x54C397B0u, 0x07B2E66Bu, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 3 (style 9)", 0x54C397B0u, 0xF4FA40F6u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Other", "Military Belt Gear 4 (style 1)", 0xEDBE13EEu, 0x44E21C90u, {0x052C28DD4E645BE0ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Other", "Military Belt Gear 4 (style 2)", 0xA2CDAED3u, 0x44E21C90u, {0x052C28DD4E645BE0ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Other", "Military Belt Gear 7 (style 1)", 0x92220D7Cu, 0x44E21C90u, {0x604BDCAD272422B4ull, 0xE44A023B2DB8AD08ull}},
    {1, 1, "Other", "Military Belt Gear 7 (style 2)", 0xE116B50Cu, 0x44E21C90u, {0x604BDCAD272422B4ull, 0xE44A023B2DB8AD08ull}},
    {1, 1, "Other", "Military Pin 1 (style 1)", 0x68529046u, 0x44E21C90u, {0x19431BA83D4DB6E4ull, 0x259E5332EA9FC78Aull}},
    {1, 1, "Other", "Military Pin 1 (style 2)", 0x7734F403u, 0x44E21C90u, {0x19431BA83D4DB6E4ull, 0x259E5332EA9FC78Aull}},
    {1, 1, "Other", "Tactical Leg Holster 1", 0xC47B3FA4u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Pants", "Kneepad Utility Cargos (Black Camo)", 0x436606B6u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Kneepad Utility Cargos (Deep Olive Camo)", 0x31BD6365u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Kneepad Utility Cargos (Earthy Green Camo)", 0x1915B216u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Cargos (Earthy Green)", 0xAAE07AF0u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Cargos (Muted Brown)", 0x9E2FF786u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Cargos (Tan)", 0x97EF550Eu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 1 (style 1)", 0x849DDE4Eu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 1 (style 2)", 0xC3A9AEA2u, 0x44E21C90u, {0x0BDB284DFE9AA16Bull, 0xD8AB84D6E479A62Aull}},
    {1, 1, "Pants", "Tactical Pants 1 (style 3)", 0x5716B523u, 0x44E21C90u, {0x33298711985DCE49ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 1 (style 4)", 0x849DDE4Eu, 0x0CA9532Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 1 (style 5)", 0x849DDE4Eu, 0x90351576u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 1 (style 6)", 0x849DDE4Eu, 0xD0E21464u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 1)", 0xA47D53FAu, 0x3B218482u, {0x25AAF93C4A9F21E7ull, 0x5727C08733A5C6BFull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 10)", 0x1CD5A36Cu, 0x0EC314C7u, {0x344FA2B9A6AEA164ull, 0x3E66882A045E8FC4ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 11)", 0xA47D53FAu, 0x0EC314C7u, {0x25AAF93C4A9F21E7ull, 0x5727C08733A5C6BFull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 12)", 0xA70DDE18u, 0x0EC314C7u, {0x604BDCAD272422B4ull, 0xFD6F254067700879ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 13)", 0xCC16F89Eu, 0x0D63AC6Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 14)", 0xA47D53FAu, 0x0D63AC6Au, {0x25AAF93C4A9F21E7ull, 0x5727C08733A5C6BFull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 15)", 0xCC16F89Eu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 16)", 0xA47D53FAu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x5727C08733A5C6BFull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 17)", 0x6A373DF9u, 0x44E21C90u, {0x052C28DD4E645BE0ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 18)", 0xA70DDE18u, 0x44E21C90u, {0x604BDCAD272422B4ull, 0xFD6F254067700879ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 19)", 0x8DD0177Fu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x43DBA4A6E89C7E24ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 2)", 0xCC16F89Eu, 0x3B218482u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 20)", 0x968B6FC7u, 0x44E21C90u, {0x344FA2B9A6AEA164ull, 0x38F72C4759165F35ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 21)", 0x389E8418u, 0x44E21C90u, {0xA818DEF90575E389ull, 0xB6652B39F971B7F6ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 22)", 0xA2E0216Eu, 0x44E21C90u, {0x75A2B2AE3367D62Dull, 0x7AADCA0701E01E3Cull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 23)", 0xE18CF809u, 0x44E21C90u, {0x3FAEFA8BBDF70FF1ull, 0x7AADCA0701E01E3Cull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 24)", 0xE636A054u, 0x44E21C90u, {0x3FAEFA8BBDF70FF1ull, 0x63919A1B79AC5094ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 25)", 0x0DA2FAFBu, 0x44E21C90u, {0x3FAEFA8BBDF70FF1ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 26)", 0x66915FFDu, 0x44E21C90u, {0x7BECE0542858499Bull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 27)", 0xCC16F89Eu, 0x0CA9532Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 28)", 0x0DA2FAFBu, 0x0CA9532Au, {0x3FAEFA8BBDF70FF1ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 29)", 0xE18CF809u, 0x0CA9532Au, {0x3FAEFA8BBDF70FF1ull, 0x7AADCA0701E01E3Cull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 3)", 0xCC16F89Eu, 0x564E82CFu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 30)", 0xCC16F89Eu, 0x89D84801u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 31)", 0x8DD0177Fu, 0x89D84801u, {0x25AAF93C4A9F21E7ull, 0x43DBA4A6E89C7E24ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 32)", 0x0DA2FAFBu, 0x89D84801u, {0x3FAEFA8BBDF70FF1ull, 0xB1CC8E679726D1D5ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 33)", 0x6A373DF9u, 0x89D84801u, {0x052C28DD4E645BE0ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 34)", 0x0F1807F1u, 0x89D84801u, {0xD40A8807ACD40BB6ull, 0xE3DC50294544F3DBull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 35)", 0x1CD5A36Cu, 0x89D84801u, {0x344FA2B9A6AEA164ull, 0x3E66882A045E8FC4ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 36)", 0xA47D53FAu, 0x89D84801u, {0x25AAF93C4A9F21E7ull, 0x5727C08733A5C6BFull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 37)", 0x6B6E1203u, 0x89D84801u, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 38)", 0x89A8A34Eu, 0x89D84801u, {0xEBF2F4587003DD16ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 39)", 0xA70DDE18u, 0x89D84801u, {0x604BDCAD272422B4ull, 0xFD6F254067700879ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 4)", 0xCC16F89Eu, 0x4818E9C8u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 40)", 0xBB4C3188u, 0x89D84801u, {0x6B90BA9B7E0C8552ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 41)", 0xA70DDE18u, 0xC1B3A374u, {0x604BDCAD272422B4ull, 0xFD6F254067700879ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 42)", 0xCC16F89Eu, 0xC1B3A374u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 5)", 0xCC16F89Eu, 0x13CB4C5Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 6)", 0x6A373DF9u, 0x0EC314C7u, {0x052C28DD4E645BE0ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 7)", 0xCC16F89Eu, 0x0EC314C7u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Pants", "Tactical Pants 2 (style 8)", 0x808C7CF4u, 0x0EC314C7u, {0x83841568BF55451Full, 0xFF64DD38E19CD13Bull}},
    {1, 1, "Pants", "Tactical Pants 2 (style 9)", 0x0F1807F1u, 0x0EC314C7u, {0xD40A8807ACD40BB6ull, 0xE3DC50294544F3DBull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 1)", 0xC9874700u, 0x44E21C90u, {0x7AF9C7C05149D111ull, 0x7C0F1FA24BC1B66Aull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 2)", 0xA22F448Eu, 0x44E21C90u, {0x7AF9C7C05149D111ull, 0xF8DF3FCDB50FEDCFull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 3)", 0x3761319Eu, 0x44E21C90u, {0x5757C6D699712526ull, 0xC848E61CAF8384CAull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 4)", 0x1AD75980u, 0x44E21C90u, {0xD3263019B60A28D1ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 5)", 0x3192DC2Du, 0x44E21C90u, {0xB690372A3E5EF3DBull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 6)", 0x237B16DEu, 0x0CA9532Au, {0xF8DF3FCDB50FEDCFull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 3 (style 7)", 0xA22F448Eu, 0x0CA9532Au, {0x7AF9C7C05149D111ull, 0xF8DF3FCDB50FEDCFull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 1)", 0xFF1F2912u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x75A2B2AE3367D62Dull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 2)", 0x9527260Eu, 0x44E21C90u, {0x3282AC605A54387Eull, 0x58E9FF65F6102E7Bull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 3)", 0xF51457BEu, 0x44E21C90u, {0x58E9FF65F6102E7Bull, 0xCF4C4762DD48829Dull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 4)", 0x03AE5413u, 0x44E21C90u, {0x58E9FF65F6102E7Bull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 5)", 0xD93DD382u, 0x44E21C90u, {0xCDDD32EE706D9886ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 6)", 0xFF1F2912u, 0x0CA9532Au, {0x326D9D8326B0AAB7ull, 0x75A2B2AE3367D62Dull}},
    {1, 1, "Pants", "Tactical Pants 4 (style 7)", 0xF40079FAu, 0x0CA9532Au, {0xCDDD32EE706D9886ull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 6 (big body, style 1)", 0xF4614076u, 0x44E21C90u, {0x51BB15FE764813B4ull, 0xA09A5736ADFBF1CCull}},
    {1, 1, "Pants", "Tactical Pants 6 (big body, style 2)", 0xC0CD72C2u, 0x44E21C90u, {0x0E60896E7DE02D39ull, 0xA09A5736ADFBF1CCull}},
    {1, 1, "Pants", "Tactical Pants 6 (big body, style 3)", 0xF4614076u, 0x0CA9532Au, {0x51BB15FE764813B4ull, 0xA09A5736ADFBF1CCull}},
    {1, 1, "Pants", "Tactical Pants 7 (style 1)", 0xBD6D0463u, 0x44E21C90u, {0x682F75490EDA43FBull, 0xDA412F9F920173BCull}},
    {1, 1, "Pants", "Tactical Pants 7 (style 2)", 0xF2FA1768u, 0x44E21C90u, {0xB690372A3E5EF3DBull, 0x0000000000000000ull}},
    {1, 1, "Pants", "Tactical Pants 7 (style 3)", 0xBD6D0463u, 0x0CA9532Au, {0x682F75490EDA43FBull, 0xDA412F9F920173BCull}},
    {1, 1, "Shirts", "Military Shirt (Gray Moss)", 0x9319F3EAu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shirts", "Quarter Zip Tactical Shirt (Brown Camo)", 0x3C8B6AFFu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shirts", "Quarter Zip Tactical Shirt (Gray Camo)", 0x2EB4CF52u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shirts", "Quarter Zip Tactical Shirt (Purple & Orange Camo)", 0xC8F303D0u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shirts", "Tactical Shirt 1 (style 1)", 0xC57BA3A5u, 0xFC734064u, {0xD5F6AE6F8340D9F8ull, 0xE65C5497B493ED90ull}},
    {1, 1, "Shirts", "Tactical Shirt 1 (style 2)", 0xC57BA3A5u, 0x05C36E72u, {0xD5F6AE6F8340D9F8ull, 0xE65C5497B493ED90ull}},
    {1, 1, "Shirts", "Tactical Shirt 1 (style 3)", 0xC57BA3A5u, 0x591B8574u, {0xD5F6AE6F8340D9F8ull, 0xE65C5497B493ED90ull}},
    {1, 1, "Shirts", "Tactical Shirt 1 (style 4)", 0xC57BA3A5u, 0x055E0D5Du, {0xD5F6AE6F8340D9F8ull, 0xE65C5497B493ED90ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 1)", 0x9175BC0Cu, 0xAAD3FFA8u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 2)", 0x6BF5A81Cu, 0xAAD3FFA8u, {0x604BDCAD272422B4ull, 0x0000000000000000ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 3)", 0xE082C0EAu, 0xDD6CF7CCu, {0x326D9D8326B0AAB7ull, 0x83841568BF55451Full}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 4)", 0x2E3FF865u, 0xDD6CF7CCu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 5)", 0x40E5425Au, 0xDD6CF7CCu, {0x344FA2B9A6AEA164ull, 0xA818DEF90575E389ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 6)", 0xC31CD675u, 0xDD6CF7CCu, {0x25AAF93C4A9F21E7ull, 0x43DBA4A6E89C7E24ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 7)", 0x6EF857FDu, 0xDD6CF7CCu, {0x344FA2B9A6AEA164ull, 0x604BDCAD272422B4ull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 8)", 0x0516A00Eu, 0xDD6CF7CCu, {0xB512E72938A8C9D5ull, 0xDA412F9F920173BCull}},
    {1, 1, "Shirts", "Tactical Shirt 2 (style 9)", 0x2E3FF865u, 0x67D422CDu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 1)", 0xABBE773Bu, 0x3D26F8C9u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 2)", 0xABBE773Bu, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 3)", 0xABBE773Bu, 0xB8CCC339u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 4)", 0xABBE773Bu, 0xBE6984FFu, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 5)", 0xABBE773Bu, 0xC90F7944u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 6)", 0xABBE773Bu, 0x1E2F0834u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 7)", 0xCF058940u, 0x1E2F0834u, {0x5892D5A63A127541ull, 0xFD6F254067700879ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 8)", 0xD56A82ADu, 0x1E2F0834u, {0xC1DDD3ED8A670316ull, 0xFD6F254067700879ull}},
    {1, 1, "Shoes", "Combat Boots 1 (style 9)", 0xC341DF75u, 0x1E2F0834u, {0x932B9BE7DE2F92F8ull, 0x0000000000000000ull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 1)", 0x9BC9EB7Fu, 0x1E2F0834u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 2)", 0x9BC9EB7Fu, 0x3D26F8C9u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 3)", 0x9BC9EB7Fu, 0x652CFD9Cu, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 4)", 0x9BC9EB7Fu, 0x6FA34840u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 5)", 0x9BC9EB7Fu, 0xB8CCC339u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 6)", 0x9BC9EB7Fu, 0xC90F7944u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 7)", 0xE49462F2u, 0x1E2F0834u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Combat Boots 2 (style 8)", 0xE49462F2u, 0x6FA34840u, {0x1532E68F8CBDF5A2ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Lightweight Tactical Boots (Black)", 0xC906E1C8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shoes", "Lightweight Tactical Boots (Earthy Green)", 0xEDD2AB63u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shoes", "Lightweight Tactical Boots (Gray)", 0x0284D4C7u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 1)", 0x96DBEBA7u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 10)", 0x2070974Fu, 0xC90F7944u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 11)", 0x96DBEBA7u, 0x1E2F0834u, {0x326D9D8326B0AAB7ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 2)", 0x0FC73F69u, 0xB8CCC339u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 3)", 0x5E4D8ACBu, 0x3D26F8C9u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 4)", 0x5E4D8ACBu, 0xBE6984FFu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 5)", 0x403124FBu, 0x356E529Bu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 6)", 0x403124FBu, 0x393A35D4u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 7)", 0x403124FBu, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 8)", 0x5E4D8ACBu, 0x1E2F0834u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 1 (style 9)", 0x2070974Fu, 0x80F262D1u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 1)", 0x9B4E0E5Bu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 10)", 0x9B4E0E5Bu, 0xBE6984FFu, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 11)", 0x9B4E0E5Bu, 0xC90F7944u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 12)", 0x9B4E0E5Bu, 0x1E2F0834u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 13)", 0x3BB8EFB7u, 0x1E2F0834u, {0x38F72C4759165F35ull, 0xE530E201D561E896ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 14)", 0x3AFD148Fu, 0x1E2F0834u, {0x37F16BBD3CF82BD9ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 15)", 0x512FA6CEu, 0x1E2F0834u, {0xAD4901E0E1AB2476ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 16)", 0x59F4D1B2u, 0x1E2F0834u, {0x68DB25F75050B20Cull, 0xF6FE62B2B303E5C2ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 17)", 0x27677776u, 0x1E2F0834u, {0x7A0C70B1A3894E98ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 2)", 0x59F4D1B2u, 0x44E21C90u, {0x68DB25F75050B20Cull, 0xF6FE62B2B303E5C2ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 3)", 0x3BB8EFB7u, 0x44E21C90u, {0x38F72C4759165F35ull, 0xE530E201D561E896ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 4)", 0x3AFD148Fu, 0x44E21C90u, {0x37F16BBD3CF82BD9ull, 0x68DB25F75050B20Cull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 5)", 0x512FA6CEu, 0x44E21C90u, {0xAD4901E0E1AB2476ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 6)", 0x27677776u, 0x44E21C90u, {0x7A0C70B1A3894E98ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 7)", 0x9B4E0E5Bu, 0x3D26F8C9u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 8)", 0x9B4E0E5Bu, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Boots 2 (style 9)", 0x9B4E0E5Bu, 0xB8CCC339u, {0x25AAF93C4A9F21E7ull, 0xC6781EFA67D2DAE7ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 1)", 0x563F7777u, 0x44E21C90u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 10)", 0x563F7777u, 0xC895831Du, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 11)", 0x563F7777u, 0xC90F7944u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 12)", 0x563F7777u, 0xE2739E7Bu, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 13)", 0x103003F4u, 0x1E2F0834u, {0x8EF3A63A7E90E66Bull, 0xF696E2E66386F821ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 14)", 0xE2A2E3E5u, 0x79235E4Au, {0x25AAF93C4A9F21E7ull, 0x838F6966AC81D9ACull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 2)", 0x422AD688u, 0x209251C0u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 3)", 0xF9C97487u, 0x356E529Bu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 4)", 0xF9C97487u, 0x6FA34840u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 5)", 0x563F7777u, 0x3D26F8C9u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 6)", 0x563F7777u, 0x50B5FAFEu, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 7)", 0x563F7777u, 0x808AAFB5u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 8)", 0x563F7777u, 0xB8CCC339u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shoes", "Tactical Shoes 1 (style 9)", 0x563F7777u, 0xB93CE448u, {0x3579E24182108F8Cull, 0xF219DFE10CD04895ull}},
    {1, 1, "Shorts", "Tactical Cargo Cutoffs (Earthy Camo)", 0x8C73A9E8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Shorts", "Tactical Shorts 1 (style 1)", 0xAD96FFE1u, 0x44E21C90u, {0x68DB25F75050B20Cull, 0xFBF1DAE41545B75Dull}},
    {1, 1, "Shorts", "Tactical Shorts 1 (style 2)", 0x3AB0FB87u, 0x44E21C90u, {0x68DB25F75050B20Cull, 0x0000000000000000ull}},
    {1, 1, "Shorts", "Tactical Shorts 1 (style 3)", 0x4EEB526Du, 0x0CA9532Au, {0xCF9CC035C9B9A855ull, 0x0000000000000000ull}},
    {1, 1, "Sweatshirts", "Army Sweatshirt (Light Gray Heather Melange)", 0xA8CD0D66u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Sweatshirts", "Stained Army Sweatshirt (Olive Small Text)", 0xA43BAEFCu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Sweatshirts", "Stained Army Sweatshirt (Olive)", 0x0F4CC9F4u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "T-Shirts & Tops", "U.S.A.M. Combat School T-Shirt (Stained White)", 0x608A5F98u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "T-Shirts & Tops", "US Army T-Shirt (Creased Off-White)", 0xE57B4E08u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 1, "Vests & Gilets", "Tactical Vest 1 (style 1)", 0x19D95918u, 0x44E21C90u, {0xAC3482C95BD9C551ull, 0xE13881F55E3F51BCull}},
    {1, 1, "Vests & Gilets", "Tactical Vest 1 (style 2)", 0x988A862Cu, 0x44E21C90u, {0xAC3482C95BD9C551ull, 0xE13881F55E3F51BCull}},
    {1, 2, "Body Armor", "Body Armor (Black)", 0xAA9DECEFu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "Body Armor (Brown Camo)", 0x5C535057u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "Body Armor (Brown)", 0x4F08B5C2u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "Body Armor (Earthy Green)", 0x39FC8BAAu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "Military Torso Armor 1", 0xDF546B39u, 0xEACFBA90u, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Body Armor", "SWAT Arm Armor 1 (style 1)", 0x71617918u, 0x44E21C90u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Arm Armor 1 (style 2)", 0x71617918u, 0x11B9F9ABu, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Arm Armor 1 (style 3)", 0x71617918u, 0xE5B8A1A9u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Armor Loadout 2 (style 1)", 0xA557781Bu, 0x44E21C90u, {0x8EAF250247F58274ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Armor Loadout 2 (style 2)", 0xA6025386u, 0x44E21C90u, {0x8EAF250247F58274ull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Leg Armor 1 (style 1)", 0x555910CFu, 0x44E21C90u, {0x4E5718C6C3FD5F0Aull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Leg Armor 1 (style 2)", 0x555910CFu, 0x11B9F9ABu, {0x4E5718C6C3FD5F0Aull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Leg Armor 1 (style 3)", 0x555910CFu, 0xE5B8A1A9u, {0x4E5718C6C3FD5F0Aull, 0x0000000000000000ull}},
    {1, 2, "Body Armor", "SWAT Torso Armor 1 (style 1)", 0x4012F4BEu, 0x44E21C90u, {0x2565FF1B35C166F7ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Body Armor", "SWAT Torso Armor 1 (style 2)", 0x8E64001Cu, 0x11B9F9ABu, {0x2565FF1B35C166F7ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Body Armor", "SWAT Torso Armor 1 (style 3)", 0x4012F4BEu, 0xD74F04D6u, {0x2565FF1B35C166F7ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Body Armor", "SWAT Torso Armor 1 (style 4)", 0x4012F4BEu, 0xE5B8A1A9u, {0x2565FF1B35C166F7ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Body Armor", "SWAT Torso Armor 2", 0xFCF85606u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xE81CDC6932EF2226ull}},
    {1, 2, "Glasses", "Tactical Goggles 2 (style 1)", 0x32BA9FF0u, 0x44E21C90u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Glasses", "Tactical Goggles 2 (style 2)", 0x32BA9FF0u, 0x07B2E66Bu, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Glasses", "Tactical Goggles 2 (style 3)", 0x32BA9FF0u, 0xF4FA40F6u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Glasses", "Tactical Goggles 2 (style 4)", 0x32BA9FF0u, 0xFA6FCBE5u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 1)", 0x14AB9757u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 2)", 0x590BBF19u, 0x4C281F72u, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 3)", 0x14AB9757u, 0x502846FFu, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 4)", 0x14AB9757u, 0x6FA34840u, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 5)", 0x14AB9757u, 0x844B8C92u, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 1 (style 6)", 0x14AB9757u, 0xB8CCC339u, {0x3812A0BCF4385975ull, 0xFA25FE0CDAF5B302ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 1)", 0x22ED33DAu, 0x44E21C90u, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 2)", 0x22ED33DAu, 0x502846FFu, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 3)", 0x22ED33DAu, 0x6FA34840u, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 4)", 0x22ED33DAu, 0x844B8C92u, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 5)", 0x22ED33DAu, 0xB8CCC339u, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Gloves", "Tactical Gloves 2 (style 6)", 0x22ED33DAu, 0x4C281F72u, {0x3E2058C81FAEA6EEull, 0x8EAF250247F58274ull}},
    {1, 2, "Hats & Caps", "Army Cap (Black)", 0xE1CD9FB3u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Army Cap (Earthy Camo)", 0xA6882921u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Army Cap (Earthy Green)", 0x7B22D257u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Army Cap 1 (style 1)", 0x13BD882Du, 0x44E21C90u, {0x2C03011A2E8361CAull, 0xE3D0E402E0FF78E7ull}},
    {1, 2, "Hats & Caps", "Army Cap 1 (style 2)", 0xFAC06371u, 0xE8CDDF6Bu, {0x3276F5C8FE1C1571ull, 0xF409F72CEE49EDE6ull}},
    {1, 2, "Hats & Caps", "Army Cap 1 (style 3)", 0xFAC06371u, 0x1465A09Bu, {0x3276F5C8FE1C1571ull, 0xF409F72CEE49EDE6ull}},
    {1, 2, "Hats & Caps", "Hat 17 (like Army Cap)", 0xDFA78B30u, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 18 (like Army Cap)", 0x9CE23A08u, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 19 (like Army Cap)", 0x499E750Au, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 20 (like Army Cap)", 0x78B79CCDu, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 21 (like Army Cap)", 0x8890BE9Fu, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 22 (like Army Cap)", 0x0935B7A7u, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 23 (like Army Cap)", 0x88F3DC47u, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Hat 24 (like Army Cap)", 0x011A40FEu, 0x44E21C90u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Old Army Cap (Earthy Green)", 0x5FAD1B6Cu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Hats & Caps", "Old Army Cap (Sandstone Digital Camo)", 0x8D5B76C8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 1)", 0xAC14A1DBu, 0x44E21C90u, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 2)", 0x5D5E2DB7u, 0x44E21C90u, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 3)", 0xF7CA208Au, 0x673DDFC2u, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 4)", 0xF7CA208Au, 0x758C7C5Fu, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 5)", 0xF7CA208Au, 0x79928467u, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 6)", 0xF7CA208Au, 0x8792206Eu, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 7)", 0xF7CA208Au, 0x87C420CAu, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 8)", 0xF7CA208Au, 0xAC77EA31u, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 1 (style 9)", 0xF7CA208Au, 0x9E0D4D5Cu, {0x8EAF250247F58274ull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Helmets", "Tactical Helmet 4 (style 1)", 0x66E7626Au, 0x44E21C90u, {0x13CCF5FA3EF5168Cull, 0x91334E6CFC9140CFull}},
    {1, 2, "Helmets", "Tactical Helmet 4 (style 2)", 0x66E7626Au, 0x9C783318u, {0x13CCF5FA3EF5168Cull, 0x91334E6CFC9140CFull}},
    {1, 2, "Helmets", "Tactical Helmet 4 (style 3)", 0xF5307F75u, 0x82350D8Cu, {0x18D8649A7495B197ull, 0x91334E6CFC9140CFull}},
    {1, 2, "Masks", "1 Hole Ski Mask (Black Rib Knit)", 0x44F79A15u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "1 Hole Ski Mask (Dollar Bills Print)", 0xE1DF5AC9u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "1 Hole Ski Mask (Gray Heather Melange)", 0x21D9D3DEu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "1 Hole Ski Mask (Paisley Pattern)", 0xFBB7879Au, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "1 Hole Ski Mask (White Pierced Skull)", 0xD27FD67Au, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "1 Hole Ski Mask (Yellow Smile)", 0x9F80B78Eu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "3 Hole Ski Mask (Green Gun Pattern)", 0x39189A55u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "3 Hole Ski Mask (Mint)", 0x652172D2u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "3 Hole Ski Mask (Navy Gun Pattern)", 0x4A623CE8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "3 Hole Ski Mask (Red Gun Pattern)", 0xA726766Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Bigness Ski Mask (Navy & Green Tiger Camo)", 0x0F9EAF68u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Full Respirator (Black)", 0xE2473AE8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Half Respirator (Black Paint Stained)", 0x8C5F3BB3u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Half Respirator (Black)", 0x78B5145Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Marcus Blake Ski Mask (Blue & Purple Geometric)", 0x222545BDu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Marcus Blake Ski Mask (White & Black Geometric)", 0xC5F31C12u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Masks", "Tactical Mask 5 (style 1)", 0xE09AC382u, 0x44E21C90u, {0xAB56D0EF8532666Bull, 0xC9146A9BE4C8E729ull}},
    {1, 2, "Masks", "Tactical Mask 5 (style 2)", 0x25063F50u, 0x44E21C90u, {0xF3FE56B5CBC3E30Full, 0x0000000000000000ull}},
    {1, 2, "Masks", "Tactical Mask 5 (style 3)", 0x5BC5F7E7u, 0x44E21C90u, {0xAB56D0EF8532666Bull, 0xF3FE56B5CBC3E30Full}},
    {1, 2, "Masks", "Tactical Mask 5 (style 4)", 0x5BC5F7E7u, 0x4B996349u, {0xAB56D0EF8532666Bull, 0xF3FE56B5CBC3E30Full}},
    {1, 2, "Masks", "Tactical Mask 5 (style 5)", 0x1AD23311u, 0x72E7B539u, {0xAB56D0EF8532666Bull, 0xF3FE56B5CBC3E30Full}},
    {1, 2, "Masks", "Tatiana Suarez Ski Mask (Purple & Green)", 0xE971E30Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Other", "Military Belt Gear 1 (style 1)", 0x8AC530E5u, 0x503F1FF3u, {0x3812A0BCF4385975ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Other", "Military Belt Gear 1 (style 2)", 0x8AC530E5u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xE9648A99E2870F62ull}},
    {1, 2, "Other", "Military Belt Gear 2 (big body, style 1)", 0x08A7C17Eu, 0x44E21C90u, {0x95FDE9269319160Eull, 0x0000000000000000ull}},
    {1, 2, "Other", "Military Belt Gear 2 (big body, style 2)", 0x79ED1E9Eu, 0x44E21C90u, {0x95FDE9269319160Eull, 0x0000000000000000ull}},
    {1, 2, "Other", "Tactical Leg Holster 1", 0xD41A4808u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xE04258F0C2377648ull}},
    {1, 2, "Other", "Tactical Shoulder Holster 1 (style 1)", 0x27EDEBA4u, 0x44E21C90u, {0x02DF496E0482EB58ull, 0x0000000000000000ull}},
    {1, 2, "Other", "Tactical Shoulder Holster 1 (style 2)", 0x8362D2D6u, 0x44E21C90u, {0x02DF496E0482EB58ull, 0x0000000000000000ull}},
    {1, 2, "Pants", "Tactical Cargos (Muted Green)", 0x5071BD4Au, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Pants", "Tactical Pants 1 (style 1)", 0x8026C797u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xF2C8F7E154CFC6B1ull}},
    {1, 2, "Pants", "Tactical Pants 1 (style 2)", 0xF51D9523u, 0x44E21C90u, {0x2B13D818F3E5E50Dull, 0x3C3E8979E6DCF578ull}},
    {1, 2, "Pants", "Tactical Pants 1 (style 3)", 0xC1FE8780u, 0x44E21C90u, {0x72EAD83E260C5ACEull, 0xBDEE4EFC1DB696C3ull}},
    {1, 2, "Pants", "Tactical Pants 1 (style 4)", 0xDB144211u, 0x44E21C90u, {0x104FC936332E200Bull, 0x0000000000000000ull}},
    {1, 2, "Pants", "Tactical Pants 1 (style 5)", 0x8026C797u, 0x0CA9532Au, {0x3812A0BCF4385975ull, 0xF2C8F7E154CFC6B1ull}},
    {1, 2, "Pants", "Tactical Pants 2 (style 1)", 0x19C3A7A2u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0x8EAF250247F58274ull}},
    {1, 2, "Pants", "Tactical Pants 2 (style 2)", 0x19C3A7A2u, 0x0CA9532Au, {0x3812A0BCF4385975ull, 0x8EAF250247F58274ull}},
    {1, 2, "Pants", "Tactical Pants 3 (style 1)", 0x8E3D6460u, 0x44E21C90u, {0xDF99ED597CAB16B6ull, 0x0000000000000000ull}},
    {1, 2, "Pants", "Tactical Pants 3 (style 2)", 0x8E3D6460u, 0x0CA9532Au, {0xDF99ED597CAB16B6ull, 0x0000000000000000ull}},
    {1, 2, "Shirts", "Quarter Zip Tactical Shirt (Brown Camo)", 0x12289416u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shirts", "Quarter Zip Tactical Shirt (Gray Camo)", 0x24F9B9B8u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shirts", "Quarter Zip Tactical Shirt (Purple & Orange Camo)", 0xF01CCFFFu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shirts", "Tactical Shirt 2 (style 1)", 0xB252A0DEu, 0x44E21C90u, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Shirts", "Tactical Shirt 2 (style 2)", 0x00B5B40Eu, 0xDD6CF7CCu, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Shirts", "Tactical Shirt 2 (style 3)", 0xB252A0DEu, 0x2DCCE421u, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Shirts", "Tactical Shirt 2 (style 4)", 0x00B5B40Eu, 0x2DCCE421u, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Shirts", "Tactical Shirt 2 (style 5)", 0xB252A0DEu, 0x67D422CDu, {0x2565FF1B35C166F7ull, 0x4EB0B1C3241D1C65ull}},
    {1, 2, "Shoes", "Combat Boots (Black)", 0x572496A3u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 1)", 0x06FCC724u, 0x44E21C90u, {0x1790F600F07B321Bull, 0xDC7B96063B7DE949ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 2)", 0x013863ACu, 0x44E21C90u, {0x54A7776760096B0Eull, 0x6B13B6B43F959856ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 3)", 0x1F5B73BFu, 0x44E21C90u, {0x60FFA39DFE9D83DAull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 4)", 0x9DE30EE0u, 0x652CFD9Cu, {0x1790F600F07B321Bull, 0xDC7B96063B7DE949ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 5)", 0x9DE30EE0u, 0x6FA34840u, {0x1790F600F07B321Bull, 0xDC7B96063B7DE949ull}},
    {1, 2, "Shoes", "Combat Boots 2 (style 6)", 0x9DE30EE0u, 0xB8CCC339u, {0x1790F600F07B321Bull, 0xDC7B96063B7DE949ull}},
    {1, 2, "Shoes", "Combat Boots 3 (style 1)", 0x153CFCCFu, 0x44E21C90u, {0x2916A0D48994052Dull, 0xF5F0E89DCD5005DAull}},
    {1, 2, "Shoes", "Combat Boots 3 (style 2)", 0x51E2C045u, 0x44E21C90u, {0x2BA1660D75BF9F43ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Combat Boots 3 (style 3)", 0x854ED3B9u, 0xB8CCC339u, {0x3E55EC597D1B179Eull, 0xF5F0E89DCD5005DAull}},
    {1, 2, "Shoes", "Combat Boots 3 (style 4)", 0x153CFCCFu, 0x6FA34840u, {0x2916A0D48994052Dull, 0xF5F0E89DCD5005DAull}},
    {1, 2, "Shoes", "Combat Boots 4 (style 1)", 0xFC8340D7u, 0x44E21C90u, {0x355C5AF5D2E876C4ull, 0x3E55EC597D1B179Eull}},
    {1, 2, "Shoes", "Combat Boots 4 (style 2)", 0xFC8340D7u, 0x6FA34840u, {0x355C5AF5D2E876C4ull, 0x3E55EC597D1B179Eull}},
    {1, 2, "Shoes", "Combat Boots 4 (style 3)", 0xFC8340D7u, 0xB8CCC339u, {0x355C5AF5D2E876C4ull, 0x3E55EC597D1B179Eull}},
    {1, 2, "Shoes", "Lightweight Tactical Boots (Black)", 0xF4F941C2u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Lightweight Tactical Boots (Earthy Green)", 0x99700AADu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Lightweight Tactical Boots (Gray)", 0xE3231E16u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 1)", 0xF2590CD3u, 0x0D64B8DAu, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 2)", 0xF2590CD3u, 0x1E2F0834u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 3)", 0xF2590CD3u, 0x3D26F8C9u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 4)", 0xF2590CD3u, 0x6FA34840u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 5)", 0xF2590CD3u, 0xB8CCC339u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 6)", 0xF2590CD3u, 0xBE6984FFu, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Boots 1 (style 7)", 0xF2590CD3u, 0xC90F7944u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 1)", 0x35629DCCu, 0x44E21C90u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 10)", 0x35629DCCu, 0xB93CE448u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 11)", 0x35629DCCu, 0xC895831Du, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 12)", 0x35629DCCu, 0xC90F7944u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 13)", 0x35629DCCu, 0xE2739E7Bu, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 14)", 0x35629DCCu, 0x209251C0u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 15)", 0x45E35EABu, 0x1E2F0834u, {0x227C0E58D6CA2AF2ull, 0xEC06BDC661ABD630ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 16)", 0xF4BD71F1u, 0x1E2F0834u, {0x7A3ED3A074933635ull, 0x9E1DE31B4981B84Full}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 17)", 0xFABC1C1Cu, 0x1E2F0834u, {0x7A3ED3A074933635ull, 0x9E1DE31B4981B84Full}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 18)", 0xE2502706u, 0x209251C0u, {0x7A3ED3A074933635ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 19)", 0xFABC1C1Cu, 0x209251C0u, {0x7A3ED3A074933635ull, 0x9E1DE31B4981B84Full}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 2)", 0x0E5A5AD7u, 0x44E21C90u, {0x7A3ED3A074933635ull, 0x0000000000000000ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 3)", 0xFABC1C1Cu, 0x44E21C90u, {0x7A3ED3A074933635ull, 0x9E1DE31B4981B84Full}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 4)", 0x35629DCCu, 0x3D26F8C9u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 5)", 0x35629DCCu, 0x50B5FAFEu, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 6)", 0x35629DCCu, 0x6FA34840u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 7)", 0x35629DCCu, 0x79235E4Au, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 8)", 0x35629DCCu, 0x808AAFB5u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Shoes", "Tactical Shoes 1 (style 9)", 0x35629DCCu, 0xB8CCC339u, {0x227C0E58D6CA2AF2ull, 0xC3710A826B814AD4ull}},
    {1, 2, "Vests & Gilets", "Tactical Vest 1", 0xAE2AA3EBu, 0x44E21C90u, {0x385281377A844A28ull, 0x42982BAE400EB1F3ull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (big body, style 1)", 0x8FAD27E6u, 0x3A6B3B19u, {0x0E60896E7DE02D39ull, 0xA09A5736ADFBF1CCull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (big body, style 2)", 0x8FAD27E6u, 0x44E21C90u, {0x0E60896E7DE02D39ull, 0xA09A5736ADFBF1CCull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (style 1)", 0x81B5E051u, 0xDCED3F1Eu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (style 2)", 0x81B5E051u, 0x13A5C63Bu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (style 3)", 0x81B5E051u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Body Armor", "Police Torso Armor 1 (style 4)", 0x9A99D035u, 0x44E21C90u, {0x3282AC605A54387Eull, 0xE9E40FF3E6F88330ull}},
    {2, 1, "Body Armor", "Police Torso Armor 2 (big body, style 1)", 0x75EF06A0u, 0x3A6B3B19u, {0x51BB15FE764813B4ull, 0xA09A5736ADFBF1CCull}},
    {2, 1, "Body Armor", "Police Torso Armor 2 (big body, style 2)", 0x75EF06A0u, 0x44E21C90u, {0x51BB15FE764813B4ull, 0xA09A5736ADFBF1CCull}},
    {2, 1, "Glasses", "Aviators Shades 10 (style 2)", 0x6C9F5BF9u, 0x44E21C90u, {0x1532E68F8CBDF5A2ull, 0xF66BCDB7F4784504ull}},
    {2, 1, "Glasses", "Aviators Shades 4 (style 1)", 0x2019393Cu, 0x44E21C90u, {0x75A2B2AE3367D62Dull, 0xF696E2E66386F821ull}},
    {2, 1, "Helmets", "Motor Helmet 4 (style 1)", 0x29E1EE24u, 0x44E21C90u, {0x7B01DF1013D9F4D7ull, 0xB16CFC6294DBBBDCull}},
    {2, 1, "Helmets", "Motor Helmet 4 (style 2)", 0xBA32983Eu, 0x44E21C90u, {0x7B01DF1013D9F4D7ull, 0xB16CFC6294DBBBDCull}},
    {2, 1, "Other", "Highway Patrol Sheriff Badge 1 (style 1)", 0xC3B1F79Fu, 0x44E21C90u, {0x8A998955581EAB95ull, 0xB9CDB626B6A79196ull}},
    {2, 1, "Other", "Highway Patrol Sheriff Badge 1 (style 2)", 0x4B294AFCu, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x8A998955581EAB95ull}},
    {2, 1, "Other", "Police Badge 1 (style 1)", 0xCA781B2Au, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0xFF64DD38E19CD13Bull}},
    {2, 1, "Other", "Police Badge 1 (style 2)", 0x17B575D5u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0xFF64DD38E19CD13Bull}},
    {2, 1, "Other", "Police Badge 3 (style 1)", 0x864D5307u, 0x44E21C90u, {0x19431BA83D4DB6E4ull, 0x3013E87C68E654F0ull}},
    {2, 1, "Other", "Police Badge 3 (style 2)", 0x676A642Cu, 0x44E21C90u, {0x040E348E159858BDull, 0xE966A3D1FAD6C01Cull}},
    {2, 1, "Other", "Police Badge 4 (style 1)", 0xC0B847DCu, 0x44E21C90u, {0xB9CDB626B6A79196ull, 0xE91A0B195DB4537Full}},
    {2, 1, "Other", "Police Badge 4 (style 2)", 0xD514E60Au, 0x44E21C90u, {0xB9CDB626B6A79196ull, 0xFB38739E1536B27Full}},
    {2, 1, "Other", "Police Badge 5 (style 1)", 0x2F808DAFu, 0x44E21C90u, {0x3C2017EFACB4CBF7ull, 0xBC5F27FD146C4DC7ull}},
    {2, 1, "Other", "Police Badge 5 (style 2)", 0x69D79A1Cu, 0x44E21C90u, {0x5E6B0A22BDDD3652ull, 0xBC5F27FD146C4DC7ull}},
    {2, 1, "Other", "Police Badge 6 (style 1)", 0x79003871u, 0x44E21C90u, {0xD958FF6A147A4DFCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Badge 6 (style 2)", 0xC2B4DDA2u, 0x44E21C90u, {0xD958FF6A147A4DFCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 1 (style 1)", 0xE15B1709u, 0x5A6DA071u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 10)", 0xE15B1709u, 0xFA6FCBE5u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 11)", 0xE15B1709u, 0xA2061B13u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 2)", 0xE15B1709u, 0xE70E223Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 3)", 0xE15B1709u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 4)", 0xE15B1709u, 0x12530C0Eu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 5)", 0x9FCC1489u, 0x5A6DA071u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 6)", 0x9FCC1489u, 0xE70E223Au, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 7)", 0x9FCC1489u, 0xF4FA40F6u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 8)", 0xE15B1709u, 0x07B2E66Bu, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 1 (style 9)", 0xE15B1709u, 0x13627DC6u, {0x25AAF93C4A9F21E7ull, 0x840523A8D5E06B7Full}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 1)", 0xB841E34Bu, 0x44E21C90u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 10)", 0x3BB8641Fu, 0xF98A33F5u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 11)", 0x3BB8641Fu, 0xFA6FCBE5u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 2)", 0x3BB8641Fu, 0x07B2E66Bu, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 3)", 0x3BB8641Fu, 0x12530C0Eu, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 4)", 0x3BB8641Fu, 0x13627DC6u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 5)", 0x3BB8641Fu, 0x3EC4BE79u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 6)", 0x3BB8641Fu, 0x544557B8u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 7)", 0x3BB8641Fu, 0xCF42DF67u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 8)", 0x3BB8641Fu, 0xDC9C7A1Au, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Duty Belt 3 (big body, style 9)", 0x3BB8641Fu, 0xF4FA40F6u, {0xA09A5736ADFBF1CCull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Officer Badge 2 (style 1)", 0x341C223Bu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Other", "Police Officer Badge 2 (style 2)", 0x836CC6BCu, 0xBE21F240u, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Other", "Police Officer Badge 2 (style 3)", 0x341C223Bu, 0x58DD28AFu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Other", "Police Officer Badge 2 (style 4)", 0x341C223Bu, 0x7E6EEE1Bu, {0x25AAF93C4A9F21E7ull, 0x326D9D8326B0AAB7ull}},
    {2, 1, "Other", "Police Officer Badge 3 (style 1)", 0x265686B0u, 0x6E926B90u, {0x25AAF93C4A9F21E7ull, 0x43DBA4A6E89C7E24ull}},
    {2, 1, "Other", "Police Officer Badge 3 (style 2)", 0x265686B0u, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x43DBA4A6E89C7E24ull}},
    {2, 1, "Other", "Police Officer Badge 4 (style 1)", 0x1FB97976u, 0x44E21C90u, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Other", "Police Officer Badge 4 (style 2)", 0xC20B4F33u, 0x44E21C90u, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Other", "Police Patch 2", 0x1118DD6Fu, 0x44E21C90u, {0xEA5A06371B0C55CEull, 0x0000000000000000ull}},
    {2, 1, "Other", "Police Shoulder Holster 1 (style 1)", 0xE77A5583u, 0x4A9B27F9u, {0xB71CA950F8EADFE5ull, 0xD3526C0B063C80E6ull}},
    {2, 1, "Other", "Police Shoulder Holster 1 (style 2)", 0xE77A5583u, 0x44E21C90u, {0xB71CA950F8EADFE5ull, 0xD3526C0B063C80E6ull}},
    {2, 1, "Other", "Police Shoulder Holster 1 (style 3)", 0x18A57C1Fu, 0x44E21C90u, {0x4E158A88DF16BFF4ull, 0x9105B3ECC14C7A49ull}},
    {2, 1, "Other", "Police Waist Holster 1", 0xFABE5FACu, 0x44E21C90u, {0x25AAF93C4A9F21E7ull, 0x0000000000000000ull}},
    {2, 1, "Other", "SWAT Patch 1", 0x2BB8E6AFu, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0xB1CC8E679726D1D5ull}},
    {2, 1, "Pants", "Duty Pants 1 (style 1)", 0xF2B3A701u, 0x4C78838Eu, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Pants", "Duty Pants 1 (style 2)", 0xA265163Au, 0x4C78838Eu, {0x8EF3A63A7E90E66Bull, 0xE966A3D1FAD6C01Cull}},
    {2, 1, "Pants", "Duty Pants 1 (style 3)", 0xF2B3A701u, 0x44E21C90u, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Pants", "Duty Pants 1 (style 4)", 0xA265163Au, 0x44E21C90u, {0x8EF3A63A7E90E66Bull, 0xE966A3D1FAD6C01Cull}},
    {2, 1, "Pants", "Duty Pants 1 (style 5)", 0x95D42982u, 0x44E21C90u, {0xCA1803977EEBCB17ull, 0x0000000000000000ull}},
    {2, 1, "Pants", "Duty Pants 2 (style 1)", 0x7408634Du, 0x44E21C90u, {0xC6781EFA67D2DAE7ull, 0xDCBF5A4D7C7A6D20ull}},
    {2, 1, "Pants", "Duty Pants 2 (style 2)", 0x7408634Du, 0x0CA9532Au, {0xC6781EFA67D2DAE7ull, 0xDCBF5A4D7C7A6D20ull}},
    {2, 1, "Pants", "Duty Pants 2 (style 3)", 0x7408634Du, 0xDAFF4881u, {0xC6781EFA67D2DAE7ull, 0xDCBF5A4D7C7A6D20ull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 1)", 0xDF1535ADu, 0x44E21C90u, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 2)", 0xDF1535ADu, 0x2B21D9EBu, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 3)", 0xDF1535ADu, 0x88B2D58Cu, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 4)", 0xDF1535ADu, 0xE1FC3200u, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 5)", 0x8980EE81u, 0x88B2D58Cu, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 6)", 0x8980EE81u, 0x2B21D9EBu, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Shirts", "Duty Shirt 1 (style 7)", 0x8980EE81u, 0xE1FC3200u, {0x3013E87C68E654F0ull, 0x45C68EFF553E0E5Bull}},
    {2, 1, "Shirts", "Duty Shirt 2 (style 1)", 0x0C3A4DB7u, 0x44E21C90u, {0x28D7F90B879EBA6Cull, 0x3579E24182108F8Cull}},
    {2, 1, "Shirts", "Duty Shirt 2 (style 2)", 0x0C3A4DB7u, 0xF245AAF8u, {0x28D7F90B879EBA6Cull, 0x3579E24182108F8Cull}},
    {2, 1, "Shirts", "Duty Shirt 2 (style 3)", 0x0C3A4DB7u, 0x2B21D9EBu, {0x28D7F90B879EBA6Cull, 0x3579E24182108F8Cull}},
    {2, 1, "Shirts", "Duty Shirt 2 (style 4)", 0x0C3A4DB7u, 0xE1FC3200u, {0x28D7F90B879EBA6Cull, 0x3579E24182108F8Cull}},
    {2, 1, "Shirts", "Duty Shirt 4", 0x33EF02C5u, 0x44E21C90u, {0xDCBF5A4D7C7A6D20ull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 6 (style 1)", 0x99746FC5u, 0x44E21C90u, {0x43DBA4A6E89C7E24ull, 0x44B2F41FDDB4734Bull}},
    {2, 1, "Shirts", "Duty Shirt 6 (style 2)", 0x17E970CFu, 0x591B8574u, {0x43DBA4A6E89C7E24ull, 0x44B2F41FDDB4734Bull}},
    {2, 1, "Shirts", "Duty Shirt 7", 0x48E537A4u, 0x44E21C90u, {0x67BDB9CC6A2F38BDull, 0xF696E2E66386F821ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 1)", 0x8A88CB28u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 10)", 0xADCC9875u, 0xB2D3D0C7u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 11)", 0xADCC9875u, 0xB3FF2432u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 2)", 0xC1596508u, 0x44E21C90u, {0x052C28DD4E645BE0ull, 0x0000000000000000ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 3)", 0xADCC9875u, 0x06BDEFE3u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 4)", 0xADCC9875u, 0x20B7B8FEu, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 5)", 0xADCC9875u, 0x479A43F6u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 6)", 0xADCC9875u, 0x895624C6u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 7)", 0xADCC9875u, 0x8A475318u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 8)", 0xADCC9875u, 0x937F9819u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Shirts", "Duty Shirt 8 (style 9)", 0xADCC9875u, 0x9C783318u, {0x326D9D8326B0AAB7ull, 0x81702EC607CCE444ull}},
    {2, 1, "Vests & Gilets", "Life Vest 3 (style 1)", 0x2039E54Du, 0x44E21C90u, {0x5E05F54BB8180FD4ull, 0xB1CC8E679726D1D5ull}},
    {2, 1, "Vests & Gilets", "Life Vest 3 (style 2)", 0x91DC6CEAu, 0x44E21C90u, {0x4F0306372E5CB13Cull, 0x8A998955581EAB95ull}},
    {2, 2, "Body Armor", "Police Torso Armor 1", 0xF6B59A13u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0x8EAF250247F58274ull}},
    {2, 2, "Body Armor", "Police Torso Armor 1 (big body)", 0x9B02140Eu, 0x44E21C90u, {0x95FDE9269319160Eull, 0x0000000000000000ull}},
    {2, 2, "Glasses", "Rectangle Shades 1 (style 1)", 0xF840C6C3u, 0x7F1615E5u, {0x2521655E94E6119Full, 0xEC06BDC661ABD630ull}},
    {2, 2, "Glasses", "Wrap Shades 2 (style 2)", 0x99BA56ABu, 0x44E21C90u, {0x2A46F54D26BB9102ull, 0x3812A0BCF4385975ull}},
    {2, 2, "Helmets", "Motor Helmet 4 (style 1)", 0xD5B2863Eu, 0x44E21C90u, {0x83D0A21E7FFBCD25ull, 0xDFF477347FAC5072ull}},
    {2, 2, "Helmets", "Motor Helmet 4 (style 2)", 0xE39700C6u, 0x44E21C90u, {0x83D0A21E7FFBCD25ull, 0xDFF477347FAC5072ull}},
    {2, 2, "Other", "Highway Patrol Sheriff Badge 1 (style 1)", 0x7DC7DD62u, 0x44E21C90u, {0x8EAF250247F58274ull, 0xCD43F95909C75EBEull}},
    {2, 2, "Other", "Highway Patrol Sheriff Badge 1 (style 2)", 0x016FBB99u, 0x44E21C90u, {0x8EAF250247F58274ull, 0xCD43F95909C75EBEull}},
    {2, 2, "Other", "Police Badge 1", 0xB5CBFCC0u, 0x44E21C90u, {0x1A9F44711FCC6BCEull, 0xEF6B3FFB9C2FC569ull}},
    {2, 2, "Other", "Police Badge 3 (style 1)", 0xB6954BFEu, 0x44E21C90u, {0x1DBEF8DDE258D670ull, 0x6E0832FEAA94C591ull}},
    {2, 2, "Other", "Police Badge 3 (style 2)", 0x6F44947Cu, 0x44E21C90u, {0x118CB1F954BAD665ull, 0x6E0832FEAA94C591ull}},
    {2, 2, "Other", "Police Badge 4 (style 1)", 0x7D483083u, 0x44E21C90u, {0x3E2058C81FAEA6EEull, 0x72EAD83E260C5ACEull}},
    {2, 2, "Other", "Police Badge 4 (style 2)", 0x48FE568Au, 0x44E21C90u, {0x36CB5213A45139F9ull, 0x3E2058C81FAEA6EEull}},
    {2, 2, "Other", "Police Badge 5 (style 1)", 0x77916505u, 0x44E21C90u, {0x1D37423FBF83F041ull, 0x0000000000000000ull}},
    {2, 2, "Other", "Police Badge 5 (style 2)", 0xCA9FCB35u, 0x44E21C90u, {0x1D37423FBF83F041ull, 0x0000000000000000ull}},
    {2, 2, "Other", "Police Badge 6 (style 1)", 0x58C1C070u, 0x44E21C90u, {0x6B3726AE056E0A24ull, 0x0000000000000000ull}},
    {2, 2, "Other", "Police Badge 6 (style 2)", 0xD8FCE7EFu, 0x44E21C90u, {0x6B3726AE056E0A24ull, 0x0000000000000000ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 1)", 0x2069FB93u, 0x5A6DA071u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 10)", 0x1CD3B40Fu, 0xF4FA40F6u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 11)", 0x1CD3B40Fu, 0x13627DC6u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 12)", 0x1CD3B40Fu, 0x07B2E66Bu, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 13)", 0x1CD3B40Fu, 0xFA6FCBE5u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 2)", 0x1CD3B40Fu, 0x5A6DA071u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 3)", 0x2069FB93u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 4)", 0x1CD3B40Fu, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 5)", 0x2069FB93u, 0x07B2E66Bu, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 6)", 0x2069FB93u, 0x13627DC6u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 7)", 0x698487CBu, 0x5A6DA071u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 8)", 0x2069FB93u, 0xF4FA40F6u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Duty Belt 1 (style 9)", 0x698487CBu, 0xFA6FCBE5u, {0x3812A0BCF4385975ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Officer Badge 2 (style 1)", 0xF713CD63u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0x3E2058C81FAEA6EEull}},
    {2, 2, "Other", "Police Officer Badge 2 (style 2)", 0xF713CD63u, 0x0DF93628u, {0x3812A0BCF4385975ull, 0x3E2058C81FAEA6EEull}},
    {2, 2, "Other", "Police Officer Badge 2 (style 3)", 0xF713CD63u, 0x305139D1u, {0x3812A0BCF4385975ull, 0x3E2058C81FAEA6EEull}},
    {2, 2, "Other", "Police Officer Badge 4 (style 1)", 0x12968468u, 0x44E21C90u, {0x5EFD6B64796D1101ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Officer Badge 4 (style 2)", 0x68125C25u, 0x44E21C90u, {0x5EFD6B64796D1101ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Officer Badge 4 (style 3)", 0x12968468u, 0x9C783318u, {0x5EFD6B64796D1101ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Other", "Police Shoulder Holster 1", 0x59652121u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xF5F0E89DCD5005DAull}},
    {2, 2, "Other", "Police Waist Holster 1", 0x57A98CD3u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0x0000000000000000ull}},
    {2, 2, "Other", "Utility Leg Holster 1 (style 1)", 0x69A9840Eu, 0x44E21C90u, {0x0C84ABA1DA98953Eull, 0x0000000000000000ull}},
    {2, 2, "Other", "Utility Leg Holster 1 (style 2)", 0xA9333C2Bu, 0x44E21C90u, {0x0C84ABA1DA98953Eull, 0x0000000000000000ull}},
    {2, 2, "Other", "Utility Leg Holster 1 (style 3)", 0x43D18B75u, 0xF441FEEAu, {0x0C84ABA1DA98953Eull, 0x0000000000000000ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 1)", 0x753EAACDu, 0x4C78838Eu, {0xDFF477347FAC5072ull, 0xEF6B3FFB9C2FC569ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 2)", 0xA6A6183Bu, 0x4C78838Eu, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 3)", 0xA6A6183Bu, 0x44E21C90u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 4)", 0x858900ADu, 0x44E21C90u, {0x5EFD6B64796D1101ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 5)", 0x934452C8u, 0x44E21C90u, {0x1DBEF8DDE258D670ull, 0x8D0AB576048238D2ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 6)", 0x043F0AECu, 0x44E21C90u, {0x3FE601453841B7C1ull, 0x0000000000000000ull}},
    {2, 2, "Pants", "Duty Pants 1 (style 7)", 0xA6A6183Bu, 0x0CA9532Au, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Pants", "Duty Pants 2 (style 1)", 0x17B00E5Fu, 0x44E21C90u, {0xE3D0E402E0FF78E7ull, 0x0000000000000000ull}},
    {2, 2, "Pants", "Duty Pants 2 (style 2)", 0x17B00E5Fu, 0x0CA9532Au, {0xE3D0E402E0FF78E7ull, 0x0000000000000000ull}},
    {2, 2, "Shirts", "Duty Shirt 1 (style 1)", 0xDC08D5E9u, 0x44E21C90u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 1 (style 2)", 0xD91F5274u, 0x44E21C90u, {0x5EFD6B64796D1101ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 1 (style 3)", 0x280CC795u, 0x44E21C90u, {0xCF33E8150110E5C8ull, 0x0000000000000000ull}},
    {2, 2, "Shirts", "Duty Shirt 1 (style 4)", 0xDC08D5E9u, 0xE1FC3200u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 1 (style 5)", 0x280CC795u, 0xE1FC3200u, {0xCF33E8150110E5C8ull, 0x0000000000000000ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 1)", 0x9503F87Au, 0x44E21C90u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 2)", 0x9503F87Au, 0x2B21D9EBu, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 3)", 0x9503F87Au, 0x937F9819u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 4)", 0x9503F87Au, 0xE1FC3200u, {0x6E0832FEAA94C591ull, 0xEC06BDC661ABD630ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 5)", 0xF1B05491u, 0x2B21D9EBu, {0x1884A5CFF263FE4Full, 0x6134999300302880ull}},
    {2, 2, "Shirts", "Duty Shirt 2 (style 6)", 0xF1B05491u, 0xE1FC3200u, {0x1884A5CFF263FE4Full, 0x6134999300302880ull}},
    {2, 2, "Shirts", "Duty Shirt 5", 0xD68B0D95u, 0x44E21C90u, {0x9B6F23983ACBEF8Aull, 0xE9F3537086D0599Aull}},
    {2, 2, "Vests & Gilets", "Life Vest 3", 0x243B4D43u, 0x44E21C90u, {0x227C0E58D6CA2AF2ull, 0x3E2058C81FAEA6EEull}},
    {4, 1, "Coveralls & Unitards", "BDC Hazmat Suit (Light Teal)", 0xFE635241u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Glasses", "Safety Glasses 1", 0x7855F272u, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xF66BCDB7F4784504ull}},
    {4, 1, "Glasses", "Safety Glasses 2 (style 1)", 0x86070DD4u, 0x44E21C90u, {0xF696E2E66386F821ull, 0xFD6F254067700879ull}},
    {4, 1, "Glasses", "Safety Glasses 2 (style 2)", 0x0B120191u, 0x44E21C90u, {0xCCC9F72EB8F17FBEull, 0x0000000000000000ull}},
    {4, 1, "Glasses", "Safety Glasses 2 (style 3)", 0x86070DD4u, 0x7F1615E5u, {0xF696E2E66386F821ull, 0xFD6F254067700879ull}},
    {4, 1, "Glasses", "Safety Glasses 2 (style 4)", 0x86070DD4u, 0xEBFD59B5u, {0xF696E2E66386F821ull, 0xFD6F254067700879ull}},
    {4, 1, "Glasses", "Safety Glasses 3", 0x65189DF3u, 0x44E21C90u, {0x4E158A88DF16BFF4ull, 0x70B312E416B5E7CAull}},
    {4, 1, "Glasses", "Safety Glasses 4 (style 1)", 0x135D2882u, 0x44E21C90u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {4, 1, "Glasses", "Safety Glasses 4 (style 2)", 0xAAE6EE44u, 0x44E21C90u, {0x43DBA4A6E89C7E24ull, 0x68DB25F75050B20Cull}},
    {4, 1, "Glasses", "Safety Goggles 1", 0xB64826CAu, 0x44E21C90u, {0x187350F4DDBBC634ull, 0x5ACA211F33D16BFCull}},
    {4, 1, "Glasses", "Safety Goggles 2 (style 1)", 0xF43209D2u, 0x44E21C90u, {0x326D9D8326B0AAB7ull, 0xA818DEF90575E389ull}},
    {4, 1, "Glasses", "Safety Goggles 2 (style 2)", 0xD6C804E9u, 0xFEED3D44u, {0x326D9D8326B0AAB7ull, 0xA818DEF90575E389ull}},
    {4, 1, "Glasses", "Safety Goggles 2 (style 3)", 0xD6C804E9u, 0xB84FC004u, {0x326D9D8326B0AAB7ull, 0xA818DEF90575E389ull}},
    {4, 1, "Glasses", "Safety Goggles 2 (style 4)", 0xD6C804E9u, 0xA1440B6Cu, {0x326D9D8326B0AAB7ull, 0xA818DEF90575E389ull}},
    {4, 1, "Glasses", "Safety Shades 1", 0x0B75E801u, 0xEBFD59B5u, {0x326D9D8326B0AAB7ull, 0xFCB2C15A352C36C0ull}},
    {4, 1, "Gloves", "Chemical Gloves 1 (style 1)", 0x1CDA9943u, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Chemical Gloves 1 (style 2)", 0x763662CEu, 0x6FA34840u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Chemical Gloves 1 (style 3)", 0x1CDA9943u, 0xB8CCC339u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Disposable Gloves 1 (style 1)", 0x1BDC3D3Bu, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Disposable Gloves 1 (style 2)", 0x8D08DD59u, 0xB8CCC339u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Disposable Gloves 1 (style 3)", 0x1BDC3D3Bu, 0x6FA34840u, {0x840523A8D5E06B7Full, 0xF696E2E66386F821ull}},
    {4, 1, "Gloves", "Heat-Resistant Gloves 1 (style 1)", 0xBCD4CB40u, 0x44E21C90u, {0x344FA2B9A6AEA164ull, 0x34A9DD59A49D9F1Eull}},
    {4, 1, "Gloves", "Heat-Resistant Gloves 1 (style 2)", 0xBCD4CB40u, 0x6FA34840u, {0x344FA2B9A6AEA164ull, 0x34A9DD59A49D9F1Eull}},
    {4, 1, "Gloves", "Heat-Resistant Gloves 1 (style 3)", 0xBCD4CB40u, 0xB8CCC339u, {0x344FA2B9A6AEA164ull, 0x34A9DD59A49D9F1Eull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 1)", 0x3DF997D0u, 0x502846FFu, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 2)", 0x1C041671u, 0x4C281F72u, {0x8B334A8E4B5B476Bull, 0xD5F6AE6F8340D9F8ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 3)", 0x3DF997D0u, 0x844B8C92u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 4)", 0x3DF997D0u, 0x664D2E1Fu, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 5)", 0x3DF997D0u, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 6)", 0x3DF997D0u, 0xB8CCC339u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Gloves", "Work Gloves 2 (style 7)", 0x3DF997D0u, 0x6FA34840u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Hats & Caps", "Uniform Hat 2 (style 1)", 0x5906909Du, 0x44E21C90u, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {4, 1, "Hats & Caps", "Uniform Hat 2 (style 2)", 0x5906909Du, 0xE8CDDF6Bu, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {4, 1, "Hats & Caps", "Uniform Hat 3 (style 1)", 0x2793022Fu, 0x44E21C90u, {0x67BDB9CC6A2F38BDull, 0xFBF1DAE41545B75Dull}},
    {4, 1, "Hats & Caps", "Uniform Hat 3 (style 2)", 0xC8D69F59u, 0x44E21C90u, {0x67BDB9CC6A2F38BDull, 0xFBF1DAE41545B75Dull}},
    {4, 1, "Helmets", "Firefighter Helmet 1", 0x31B09AF3u, 0x44E21C90u, {0x5005C24D8BA94635ull, 0x77914D6049C65520ull}},
    {4, 1, "Helmets", "Flight Helmet (Gray Gloss)", 0xC117F097u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Helmets", "Flight Helmet (Matte Green Star)", 0xF0904F87u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Helmets", "Flight Helmet (White Gloss)", 0xD2FD9462u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 1)", 0x60468E96u, 0x44E21C90u, {0x12129CABE5AC2001ull, 0xD715E9B8C84BDE81ull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 2)", 0xD890D490u, 0x44E21C90u, {0x12129CABE5AC2001ull, 0xD715E9B8C84BDE81ull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 3)", 0x169E0978u, 0x44E21C90u, {0x12129CABE5AC2001ull, 0xA09A5736ADFBF1CCull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 4)", 0x12FE9826u, 0x44E21C90u, {0x12129CABE5AC2001ull, 0x5247E96F232275F7ull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 5)", 0xD890D490u, 0x3780D8C6u, {0x12129CABE5AC2001ull, 0xD715E9B8C84BDE81ull}},
    {4, 1, "Helmets", "Safety Helmet 1 (style 6)", 0x12FE9826u, 0x3780D8C6u, {0x12129CABE5AC2001ull, 0x5247E96F232275F7ull}},
    {4, 1, "Helmets", "Safety Helmet 2 (style 1)", 0x8E86C07Du, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Helmets", "Safety Helmet 2 (style 2)", 0xBAE2FE3Bu, 0x44E21C90u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Helmets", "Safety Helmet 2 (style 3)", 0x8E86C07Du, 0x3780D8C6u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Helmets", "Safety Helmet 2 (style 4)", 0xBAE2FE3Bu, 0x3780D8C6u, {0x840523A8D5E06B7Full, 0xDCBF5A4D7C7A6D20ull}},
    {4, 1, "Jackets & Coats", "Medical Coat 1", 0xC79F93E7u, 0x44E21C90u, {0x838F6966AC81D9ACull, 0xCBF875A922B7519Aull}},
    {4, 1, "Masks", "Surgical Mask (Light Blue)", 0xA5897208u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Other", "Construction Belt Gear 1", 0x5CE95AAFu, 0x44E21C90u, {0x12129CABE5AC2001ull, 0x939E9A80FE0701D5ull}},
    {4, 1, "Other", "Construction Belt Gear 2", 0x6B237723u, 0x44E21C90u, {0x3579E24182108F8Cull, 0x68DB25F75050B20Cull}},
    {4, 1, "Other", "Construction Belt Gear 3 (style 1)", 0x307A81D2u, 0x44E21C90u, {0xC6781EFA67D2DAE7ull, 0xFD6F254067700879ull}},
    {4, 1, "Other", "Construction Belt Gear 3 (style 2)", 0x8EA3CEBAu, 0x44E21C90u, {0x37F16BBD3CF82BD9ull, 0x0000000000000000ull}},
    {4, 1, "Other", "Construction Belt Gear 4 (style 1)", 0xC46C85FAu, 0x44E21C90u, {0x19431BA83D4DB6E4ull, 0xF409F72CEE49EDE6ull}},
    {4, 1, "Other", "Construction Belt Gear 4 (style 2)", 0x4EBFBE5Cu, 0x44E21C90u, {0xBC9FF63ECE77DB3Cull, 0xF409F72CEE49EDE6ull}},
    {4, 1, "Other", "Medical Dressing 1", 0x913C73C9u, 0x44E21C90u, {0x83F67AB793458094ull, 0xCBF875A922B7519Aull}},
    {4, 1, "Other", "Medical Dressing 2", 0x9F952393u, 0x44E21C90u, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Dressing 3", 0x61434C7Du, 0x44E21C90u, {0xFBF1DAE41545B75Dull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Dressing 4", 0xC7E38FB9u, 0x44E21C90u, {0x83F67AB793458094ull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Dressing 5 (style 1)", 0x21A6E7F2u, 0x44E21C90u, {0x7D5C1964D94F2D9Dull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Dressing 5 (style 2)", 0x88684DBAu, 0x44E21C90u, {0x7D5C1964D94F2D9Dull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Sling 1 (style 1)", 0x255EB328u, 0x44E21C90u, {0x0520920FDF951443ull, 0x0000000000000000ull}},
    {4, 1, "Other", "Medical Sling 1 (style 2)", 0x2C5B48EDu, 0x44E21C90u, {0x0520920FDF951443ull, 0x0000000000000000ull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 1)", 0x3DD534FAu, 0x44E21C90u, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 2)", 0x32D06F51u, 0x44E21C90u, {0x3013E87C68E654F0ull, 0xBC297A62B8001BACull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 3)", 0x4AF0858Au, 0x44E21C90u, {0xF696E2E66386F821ull, 0xFBF1DAE41545B75Dull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 4)", 0xE130443Bu, 0x44E21C90u, {0x5829161BB0C5BA84ull, 0xDF22CD07E713921Cull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 5)", 0x3DD534FAu, 0xDAFF4881u, {0x3013E87C68E654F0ull, 0xF696E2E66386F821ull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 6)", 0x32D06F51u, 0xDAFF4881u, {0x3013E87C68E654F0ull, 0xBC297A62B8001BACull}},
    {4, 1, "Pants", "Scrubs Pants 1 (style 7)", 0xE130443Bu, 0xDAFF4881u, {0x5829161BB0C5BA84ull, 0xDF22CD07E713921Cull}},
    {4, 1, "Pants", "Utility Pants (Tan)", 0x6DDA00E0u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Pants", "Weathered Utility Pants (Dark Blue)", 0x5C33DEB0u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Pants", "Weathered Utility Pants (Stone)", 0x66C9F3DCu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Pants", "Weathered Utility Pants (Tan)", 0x7F99A45Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Crocodile Work Boots (Chestnut)", 0xBA5B341Fu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Leather Work Boots (Black Crocodile)", 0xAB749652u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Leather Work Boots (Black)", 0x8CD5D915u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Leather Work Boots (Dark Brown)", 0x7D943A92u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Leather Work Boots (Dark Taupe)", 0x231CF814u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Leather Work Boots (Light Brown)", 0x99EFF349u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Old Leather Work Boots (Distressed Black)", 0x91E08F75u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Old Leather Work Boots (Distressed Dark Brown)", 0x3C30B7CCu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Old Leather Work Boots (Distressed Faded Black)", 0x66A18CADu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "Shoes", "Old Leather Work Boots (Ecru Suede)", 0x5459E81Eu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 1, "T-Shirts & Tops", "Scrubs T-Shirt 1 (style 1)", 0x7B426DC2u, 0x44E21C90u, {0x3579E24182108F8Cull, 0xCBF875A922B7519Aull}},
    {4, 1, "T-Shirts & Tops", "Scrubs T-Shirt 1 (style 2)", 0x1A0EB4A2u, 0xCF0F312Fu, {0x3013E87C68E654F0ull, 0x3579E24182108F8Cull}},
    {4, 2, "Coveralls & Unitards", "BDC Hazmat Suit (Light Teal)", 0xDB6FFE03u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Dresses & Jumpsuits", "Uniform Dress 2", 0xE5B26DEEu, 0x44E21C90u, {0x76EA8FAE9274D7CBull, 0x0000000000000000ull}},
    {4, 2, "Glasses", "Safety Glasses 1 (style 1)", 0xF796E25Eu, 0x44E21C90u, {0xA902C049B4973B6Dull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Glasses", "Safety Glasses 1 (style 2)", 0xF796E25Eu, 0x7F1615E5u, {0xA902C049B4973B6Dull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Glasses", "Safety Goggles 2 (style 1)", 0x11F6BBA5u, 0x44E21C90u, {0xCF33E8150110E5C8ull, 0xDF99ED597CAB16B6ull}},
    {4, 2, "Glasses", "Safety Goggles 2 (style 2)", 0x11F6BBA5u, 0xA1440B6Cu, {0xCF33E8150110E5C8ull, 0xDF99ED597CAB16B6ull}},
    {4, 2, "Glasses", "Safety Goggles 2 (style 3)", 0xBB94DAA2u, 0xB84FC004u, {0xCF33E8150110E5C8ull, 0xDF99ED597CAB16B6ull}},
    {4, 2, "Gloves", "Chemical Gloves 1 (style 1)", 0xC83F0AD1u, 0x44E21C90u, {0x3812A0BCF4385975ull, 0xE3D0E402E0FF78E7ull}},
    {4, 2, "Gloves", "Chemical Gloves 1 (style 2)", 0x60FA1740u, 0x31F79A64u, {0x3812A0BCF4385975ull, 0xE3D0E402E0FF78E7ull}},
    {4, 2, "Gloves", "Chemical Gloves 1 (style 3)", 0x60FA1740u, 0x6FA34840u, {0x3812A0BCF4385975ull, 0xE3D0E402E0FF78E7ull}},
    {4, 2, "Gloves", "Chemical Gloves 1 (style 4)", 0x60FA1740u, 0x779DD32Bu, {0x3812A0BCF4385975ull, 0xE3D0E402E0FF78E7ull}},
    {4, 2, "Gloves", "Chemical Gloves 1 (style 5)", 0xC83F0AD1u, 0xB8CCC339u, {0x3812A0BCF4385975ull, 0xE3D0E402E0FF78E7ull}},
    {4, 2, "Gloves", "Disposable Gloves 1 (style 1)", 0x9FB60164u, 0x31F79A64u, {0x2916A0D48994052Dull, 0x6E0832FEAA94C591ull}},
    {4, 2, "Gloves", "Disposable Gloves 1 (style 2)", 0x9FB60164u, 0x44E21C90u, {0x2916A0D48994052Dull, 0x6E0832FEAA94C591ull}},
    {4, 2, "Gloves", "Disposable Gloves 1 (style 3)", 0x9FB60164u, 0x6FA34840u, {0x2916A0D48994052Dull, 0x6E0832FEAA94C591ull}},
    {4, 2, "Gloves", "Disposable Gloves 1 (style 4)", 0x9FB60164u, 0xB8CCC339u, {0x2916A0D48994052Dull, 0x6E0832FEAA94C591ull}},
    {4, 2, "Gloves", "Heat-Resistant Gloves 1 (style 1)", 0x2DEB206Bu, 0x44E21C90u, {0x11EA70952F917798ull, 0x186203F95F2451F4ull}},
    {4, 2, "Gloves", "Heat-Resistant Gloves 1 (style 2)", 0x2DEB206Bu, 0x6FA34840u, {0x11EA70952F917798ull, 0x186203F95F2451F4ull}},
    {4, 2, "Gloves", "Heat-Resistant Gloves 1 (style 3)", 0x2DEB206Bu, 0xB8CCC339u, {0x11EA70952F917798ull, 0x186203F95F2451F4ull}},
    {4, 2, "Gloves", "Work Gloves 1 (style 1)", 0x76F2EC5Fu, 0x779DD32Bu, {0x29579656FC2E790Bull, 0x6B13B6B43F959856ull}},
    {4, 2, "Gloves", "Work Gloves 1 (style 2)", 0x76F2EC5Fu, 0x44E21C90u, {0x29579656FC2E790Bull, 0x6B13B6B43F959856ull}},
    {4, 2, "Gloves", "Work Gloves 1 (style 3)", 0x76F2EC5Fu, 0x6FA34840u, {0x29579656FC2E790Bull, 0x6B13B6B43F959856ull}},
    {4, 2, "Gloves", "Work Gloves 1 (style 4)", 0x76F2EC5Fu, 0xB8CCC339u, {0x29579656FC2E790Bull, 0x6B13B6B43F959856ull}},
    {4, 2, "Gloves", "Work Gloves 2 (style 1)", 0xA89263D4u, 0x779DD32Bu, {0x1FCBB1C72C678314ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Gloves", "Work Gloves 2 (style 2)", 0xA89263D4u, 0x44E21C90u, {0x1FCBB1C72C678314ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Gloves", "Work Gloves 2 (style 3)", 0xA89263D4u, 0xB8CCC339u, {0x1FCBB1C72C678314ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Gloves", "Work Gloves 2 (style 4)", 0xA89263D4u, 0x6FA34840u, {0x1FCBB1C72C678314ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Gloves", "Work Gloves 3 (style 1)", 0xDC0F835Fu, 0x779DD32Bu, {0xA902C049B4973B6Dull, 0xF78BB15D0A04C78Bull}},
    {4, 2, "Gloves", "Work Gloves 3 (style 2)", 0xDC0F835Fu, 0x44E21C90u, {0xA902C049B4973B6Dull, 0xF78BB15D0A04C78Bull}},
    {4, 2, "Gloves", "Work Gloves 3 (style 3)", 0xDC0F835Fu, 0xB8CCC339u, {0xA902C049B4973B6Dull, 0xF78BB15D0A04C78Bull}},
    {4, 2, "Gloves", "Work Gloves 3 (style 4)", 0xDC0F835Fu, 0x6FA34840u, {0xA902C049B4973B6Dull, 0xF78BB15D0A04C78Bull}},
    {4, 2, "Helmets", "Firefighter Helmet 1 (style 1)", 0x41AF55EDu, 0x44E21C90u, {0x11EA70952F917798ull, 0x186203F95F2451F4ull}},
    {4, 2, "Helmets", "Firefighter Helmet 1 (style 2)", 0xC0EF1B4Eu, 0x44E21C90u, {0x11EA70952F917798ull, 0x186203F95F2451F4ull}},
    {4, 2, "Helmets", "Flight Helmet (Gray Gloss)", 0x76406B42u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Flight Helmet (Matte Green Star)", 0x6503C8C9u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Flight Helmet (White Gloss)", 0x8B1194E4u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Safety Helmet 1 (style 1)", 0xADA7C316u, 0x44E21C90u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Safety Helmet 1 (style 2)", 0xD107863Bu, 0x44E21C90u, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Safety Helmet 1 (style 3)", 0xADA7C316u, 0x82350D8Cu, {0x6B13B6B43F959856ull, 0x0000000000000000ull}},
    {4, 2, "Helmets", "Safety Helmet 2 (style 1)", 0xFC32E02Bu, 0x44E21C90u, {0x3E23F87473452878ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Helmets", "Safety Helmet 2 (style 2)", 0x0B002922u, 0x44E21C90u, {0x3E23F87473452878ull, 0x459C419416AF4DEEull}},
    {4, 2, "Helmets", "Safety Helmet 2 (style 3)", 0x8AEE088Fu, 0x44E21C90u, {0x3E23F87473452878ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Helmets", "Safety Helmet 2 (style 4)", 0xFC32E02Bu, 0x82350D8Cu, {0x3E23F87473452878ull, 0xF5F0E89DCD5005DAull}},
    {4, 2, "Jackets & Coats", "Medical Coat 1", 0xF62780C9u, 0x44E21C90u, {0x349B33985FEEC9F7ull, 0x760D5222AD5900E4ull}},
    {4, 2, "Masks", "Surgical Mask (Light Blue)", 0x4746AC23u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Other", "Construction Belt Gear 3", 0xC041DAA3u, 0x44E21C90u, {0x2150BE95D2792715ull, 0x0000000000000000ull}},
    {4, 2, "Other", "Construction Belt Gear 4", 0xCE7EF71Du, 0x44E21C90u, {0x1FBF3726A9B86031ull, 0x0000000000000000ull}},
    {4, 2, "Other", "Medical Dressing 5 (style 1)", 0x25E4A500u, 0x44E21C90u, {0xD8731427EBEAE732ull, 0x0000000000000000ull}},
    {4, 2, "Other", "Medical Dressing 5 (style 2)", 0xAEA07451u, 0x44E21C90u, {0xD8731427EBEAE732ull, 0x0000000000000000ull}},
    {4, 2, "Pants", "Scrubs Pants 1 (style 1)", 0x441170A9u, 0x44E21C90u, {0x0947CEAB51DCE8E2ull, 0x5EFD6B64796D1101ull}},
    {4, 2, "Pants", "Scrubs Pants 1 (style 2)", 0x1953CCFAu, 0xDAFF4881u, {0x5EFD6B64796D1101ull, 0x0000000000000000ull}},
    {4, 2, "Shoes", "Ankle Work Boots (Black Leather)", 0xE54125F5u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Shoes", "Ankle Work Boots (Black)", 0xD59D86AEu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Shoes", "Ankle Work Boots (Brown)", 0x08BBECEAu, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "Shoes", "Ankle Work Boots (Taupe Leather)", 0x62F49FD3u, 0x00000000u, {0x0000000000000000ull, 0x0000000000000000ull}},
    {4, 2, "T-Shirts & Tops", "Scrubs T-Shirt 1", 0x7D9F4157u, 0x44E21C90u, {0x1EBAB311D07DAA18ull, 0x760D5222AD5900E4ull}},
};
constexpr int kPieceCount = static_cast<int>(sizeof(kPieces) / sizeof(kPieces[0]));

// ---- the game's routines, under SEH (no C++ objects in these frames) ----
int sehModel(uint64_t base, uint64_t key, uint32_t* number, uint64_t* record) {
    __try {
        uint32_t n = kNoModel;
        const uint64_t r = reinterpret_cast<ModelFn>(base + kRvaModel)(key, &n, 1);
        *number = n & kNoModel;
        *record = r;
        return r && *number != kNoModel ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
int sehLook(uint64_t base, uint32_t number, uint32_t index, Key* key) {
    __try {
        memset(key->b, 0, sizeof(key->b));
        reinterpret_cast<LookFn>(base + kRvaLook)(key->b, number, index);
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
// 1 taken, 0 not yet, 2 no outfit record yet, -1 fault
int sehDress(uint64_t base, uint64_t ped, const Key* key) {
    __try {
        const uint64_t record = reinterpret_cast<RecordFn>(base + kRvaRecord)(key->b);
        if (record < 0x10000) return 2;
        const uint64_t stamp = *reinterpret_cast<const uint64_t*>(record + kStampOff);
        alignas(16) vharmour::Delegate none[2];
        memset(none, 0, sizeof(none));
        return reinterpret_cast<DressFn>(base + kRvaDress)(ped, key->b, 2, stamp, &none[0], &none[1]) ? 1 : 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}
int sehKeyPack(uint64_t base, uint32_t item, uint32_t body, uint32_t pack, Key* key) {
    __try {
        memset(key->b, 0, sizeof(key->b));
        reinterpret_cast<vharmour::KeyFn>(base + vharmour::kRvaKey)(key->b, item, body, pack);
        uint32_t got = 0;
        memcpy(&got, key->b, sizeof(got));
        if (got != item) return 0;
        key->b[10] = 0x0F;
        return 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return -1; }
}

int g_state = 0;  // 0 unchecked, 1 ready, -1 off (other build or a fault)
uint64_t g_base = 0;
bool ready() {
    if (g_state) return g_state > 0;
    g_state = -1;
    g_base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!g_base || getGameVersion() != vhwallet::kGameBuild || !nativeExists(vharmour::kWearPiece)) return false;
    const bool ok = gameCodeMatches(g_base + vharmour::kRvaResolve, vharmour::kResolveSig, sizeof(vharmour::kResolveSig)) &&
                    gameCodeMatches(g_base + vharmour::kRvaKey, vharmour::kKeySig, sizeof(vharmour::kKeySig)) &&
                    gameCodeMatches(g_base + vharmour::kRvaResident, vharmour::kResidentSig, sizeof(vharmour::kResidentSig)) &&
                    gameCodeMatches(g_base + vharmour::kRvaRequest, vharmour::kRequestSig, sizeof(vharmour::kRequestSig)) &&
                    gameCodeMatches(g_base + kRvaModel, kModelSig, sizeof(kModelSig)) &&
                    gameCodeMatches(g_base + kRvaLook, kLookSig, sizeof(kLookSig)) &&
                    gameCodeMatches(g_base + kRvaRecord, kRecordSig, sizeof(kRecordSig)) &&
                    gameCodeMatches(g_base + kRvaDress, kDressSig, sizeof(kDressSig));
    if (!ok) { logLine("ViceMenu: uniforms: the game's look routines are not where 1.0.2.1 has them - off"); return false; }
    g_state = 1;
    return true;
}
void fault(const char* what) {
    g_state = -1;
    logLine((std::string("ViceMenu: uniforms: ") + what + " faulted - switched off for this session").c_str());
}
uint64_t cpedOf(const Ped& p) {
    alignas(16) uint64_t guid[2] = {p.a, p.b};
    uint64_t ped = 0;
    if (sehWsResolve(g_base + vharmour::kRvaResolve, guid, &ped)) { fault("the ped resolver"); return 0; }
    return ped;
}
uint64_t modelRecordOf(uint64_t ped) {
    uint64_t r = 0;
    return ped && readGame(ped + vharmour::kModelInfoOff, r) && vhwallet::plausiblePointer(r) ? r : 0;
}
// The body value the key builder wants (armour.inc's rule: the model's +0x264 field).
int bodyOf(uint64_t ped) {
    const uint64_t model = modelRecordOf(ped);
    uint32_t type = 0;
    if (!model || !readGame(model + vharmour::kBodyTypeOff, type)) return -1;
    return type != 0 && type != vharmour::kBodyTypeOther ? 1 : 0;
}
// Look `index` of the model with this key. 1 ok, 0 none, -1 fault.
int lookKey(uint64_t modelKey, int index, Key* key, uint32_t* idOut) {
    uint32_t number = 0, filed = 0;
    uint64_t record = 0;
    const int m = sehModel(g_base, modelKey, &number, &record);
    if (m < 0) { fault("the model lookup"); return -1; }
    if (!m || !readGame(record + kFiledOff, filed) || !filed) return 0;
    if (sehLook(g_base, number, static_cast<uint32_t>(index), key) < 0) return 0;  // asked again later
    uint32_t id = 0, under = 0;
    memcpy(&id, key->b, 4);
    memcpy(&under, key->b + 4, 4);
    if (!id || under != filed) return 0;
    if (idOut) *idOut = id;
    return 1;
}
int lookCount(uint64_t modelKey) {
    static std::map<uint64_t, int> known;
    const auto it = known.find(modelKey);
    if (it != known.end()) return it->second;
    Key k{};
    uint32_t first = 0, id = 0;
    int n = 0;
    for (; n < 32; ++n) {
        const int r = lookKey(modelKey, n, &k, &id);
        if (r < 0) return -1;
        if (!r || (n > 0 && id == first)) break;
        if (!n) first = id;
    }
    if (n) known[modelKey] = n;
    return n;
}

// ---- menu state ----
int g_donor = 0, g_look = 0, g_group = 0, g_piece = 0;
bool g_keep = false;
const int kGroups[] = {2, 1, 4};
std::vector<int> g_list;  // kPieces indices on the piece row (group and your body)
struct Worn { uint32_t item, pack; uint64_t pin[2]; std::string name; };
std::vector<Worn> g_worn;                  // pieces put on by this page (taken off with "take off all")
uint64_t g_keptDonor = 0;                  // the look to put on again after loads (0 none)
int g_keptIndex = 0;
bool g_ownLook = false;                    // the last look was your own (nothing to keep)

// One job at a time on the script fiber, ticked every frame.
struct Job {
    int kind = 0;  // 0 idle, 1 a whole look, 2 a piece
    bool quiet = false;
    Ped ped;
    uint64_t record = 0;  // the ped's model record at the start (a change ends the job)
    Key key{};
    uint32_t id = 0;
    std::string name;
    Worn piece{};
    int body = 0, pinAt = 0;
    ULONGLONG t0 = 0, nextAsk = 0, nextTry = 0, until = 0;
    std::vector<Worn> queue;  // pieces still to put on again after a load
} g_job;

void say(const std::string& text) {
    if (g_job.quiet) logLine(("ViceMenu: uniforms: " + text).c_str());
    else notify(text);
}

std::vector<std::string> donorNames() {
    std::vector<std::string> n;
    for (const Donor& d : kDonors) n.push_back(d.label);
    return n;
}
std::vector<std::string> lookNames() {
    std::vector<std::string> n;
    for (int i = 1; i <= 12; ++i) n.push_back("Look " + std::to_string(i));
    return n;
}
void refreshPieces() {
    const bool male = PED::IS_PED_MALE(me()) != FALSE;
    g_list.clear();
    const int group = kGroups[std::clamp(g_group, 0, 2)];
    for (int i = 0; i < kPieceCount; ++i)
        if (kPieces[i].group == group && kPieces[i].gender == (male ? 1 : 2)) g_list.push_back(i);
    std::vector<std::string> o;
    for (int i : g_list) o.push_back(std::string(kPieces[i].cat) + ": " + kPieces[i].name);
    if (o.empty()) o.push_back("(none for this body)");
    if (Item* row = pageRow(WANTED_P, "Uniform piece")) {
        row->options = std::move(o);
        g_piece = std::clamp(g_piece, 0, static_cast<int>(row->options.size()) - 1);
    }
}

bool startLook(uint64_t donor, int index, const std::string& name, bool quiet) {
    if (g_job.kind) { if (!quiet) notify("Uniforms: still busy - a moment"); return false; }
    g_job = {};
    g_job.quiet = quiet;
    if (!ready()) { say("Uniforms: needs game build 1.0.2.1 (the look routines did not match - log)"); return false; }
    const Ped p = me();
    if (!p.valid() || !ENTITY::DOES_ENTITY_EXIST(p) || ENTITY::IS_ENTITY_DEAD(p)) { say("Uniforms: no player character right now"); return false; }
    const uint64_t ped = cpedOf(p);
    if (!ped) return false;
    const int count = lookCount(donor);
    if (count <= 0) { say("Uniforms: " + name + " has no look the game can read right now (try again near a town)"); return false; }
    const int i = std::clamp(index, 0, count - 1);
    if (lookKey(donor, i, &g_job.key, &g_job.id) != 1) { say("Uniforms: the look could not be read - try again"); return false; }
    g_job.kind = 1;
    g_job.ped = p;
    g_job.record = modelRecordOf(ped);
    g_job.name = name + " (look " + std::to_string(i + 1) + " of " + std::to_string(count) + ")";
    g_job.t0 = GetTickCount64();
    g_job.nextTry = g_job.t0 + 750;
    return true;
}

void wearChosenLook() {
    const Donor& d = kDonors[std::clamp(g_donor, 0, kDonorCount - 1)];
    if (startLook(d.key, g_look, d.label, false)) {
        g_keptDonor = d.key;
        g_keptIndex = g_look;
        g_ownLook = false;
        notify("Uniforms: " + std::string(d.label) + " - loading...");
    }
}
void ownLook() {
    const uint64_t mine = ENTITY::GET_ENTITY_MODEL(me());
    if (startLook(mine, 0, "your own look", false)) {
        g_keptDonor = 0;
        g_ownLook = true;
        g_worn.clear();
        notify("Uniforms: back to your own look - your saved outfits are at any wardrobe");
    }
}

bool startPiece(const Worn& w, bool quiet) {
    if (g_job.kind) { if (!quiet) notify("Uniforms: still busy - a moment"); return false; }
    g_job = {};
    g_job.quiet = quiet;
    if (!ready()) { say("Uniforms: needs game build 1.0.2.1 (log)"); return false; }
    const Ped p = me();
    const uint64_t ped = p.valid() && ENTITY::DOES_ENTITY_EXIST(p) ? cpedOf(p) : 0;
    const int body = ped ? bodyOf(ped) : -1;
    if (body < 0) { say("Uniforms: your character could not be read right now"); return false; }
    g_job.kind = 2;
    g_job.ped = p;
    g_job.record = modelRecordOf(ped);
    g_job.piece = w;
    g_job.body = body;
    g_job.name = w.name;
    g_job.t0 = GetTickCount64();
    g_job.until = g_job.t0 + 6000;
    return true;
}
void wearChosenPiece() {
    if (g_list.empty()) refreshPieces();
    if (g_list.empty()) return notify("Uniforms: no pieces of this group for your body");
    const Piece& x = kPieces[g_list[static_cast<size_t>(std::clamp(g_piece, 0, static_cast<int>(g_list.size()) - 1))]];
    Worn w{x.item, x.pack, {x.pin[0], x.pin[1]}, x.name};
    if (startPiece(w, false)) notify(std::string("Uniforms: ") + x.name + " - loading...");
}
void takeOffAll() {
    const Ped p = me();
    int n = 0;
    for (const Worn& w : g_worn) { vh::invoke<void>(kTakeOff, p, w.item); ++n; }
    g_worn.clear();
    notify(n ? "Uniforms: " + std::to_string(n) + " piece(s) taken off" : "Uniforms: no piece from this page is on");
}

// "On top in the wardrobe": the pieces of this list that the game's item catalogue has (109, all in
// ViceHook_Clothing.tsv) go into Jason's or Lucia's wardrobe through the clothing library's own add queue, so they can
// be worn at any wardrobe and the save keeps them. Kit pieces have no catalogue item: the game would throw them out.
}  // namespace vhuni
void loadClothing();
namespace vhuni {
void toWardrobe() {
    if (!g_wardrobeQueue.empty()) return notify("Wardrobe: still adding the last list - a moment");
    if (g_wardrobeCheck.pending) return notify("Wardrobe: the last item is still being checked - try again in a moment");
    if (!g_clothesLoaded) loadClothing();
    std::vector<int> queue;
    int listed = 0;
    for (const Piece& x : kPieces) {
        if (x.pin[0]) continue;
        for (size_t i = 0; i < g_clothes.size(); ++i)
            if (g_clothes[i].hash == x.item) { queue.push_back(static_cast<int>(i)); ++listed; break; }
    }
    if (queue.empty()) return notify("Wardrobe: none of the uniform pieces is in the clothing catalogue file");
    g_wardrobeQueue = std::move(queue);
    g_wardrobeQueueAt = 0;
    g_wardrobeAdded = g_wardrobeSkipped = g_wardrobeFailed = 0;
    logLine(("ViceMenu: uniforms: " + std::to_string(listed) + " catalogue pieces queued for the wardrobe").c_str());
    notify("Wardrobe: adding up to " + std::to_string(listed) + " uniform pieces (yours only, not owned) - save afterwards to keep them");
}

// Kit pins: look 0 of a model that wears the piece, asked for so the game registers its kit. 1 asked, 0 no, -1 fault.
int askPin(uint64_t model) {
    Key k{};
    if (!model || lookKey(model, 0, &k, nullptr) != 1) return 0;
    const int r = vharmour::sehRequest(g_base, &k);
    if (r < 0) fault("the request");
    return r;
}

void finish(const std::string& text) {
    const bool quiet = g_job.quiet;
    std::vector<Worn> rest = std::move(g_job.queue);
    g_job.kind = 0;
    if (quiet) logLine(("ViceMenu: uniforms: " + text).c_str());
    else notify(text);
    if (!rest.empty()) {
        const Worn next = rest.front();
        rest.erase(rest.begin());
        if (startPiece(next, true)) g_job.queue = std::move(rest);
    }
}

void tickJob() {
    if (!g_job.kind || g_state < 0) { if (g_state < 0) g_job.kind = 0; return; }
    const ULONGLONG now = GetTickCount64();
    const Ped p = me();
    if (p != g_job.ped || !ENTITY::DOES_ENTITY_EXIST(p)) { g_job.kind = 0; return; }
    const uint64_t ped = cpedOf(p);
    if (!ped || modelRecordOf(ped) != g_job.record) { g_job.kind = 0; return; }
    char b[260];
    if (g_job.kind == 1) {
        const int in = vharmour::sehResident(g_base, &g_job.key);
        if (in < 0) return fault("the resident check");
        if (!in && now >= g_job.nextAsk) {
            g_job.nextAsk = now + 1000;
            if (vharmour::sehRequest(g_base, &g_job.key) < 0) return fault("the request");
        }
        if (in && g_job.nextTry > now + 0) g_job.nextTry = now;
        if (now < g_job.nextTry) return;
        const int r = sehDress(g_base, ped, &g_job.key);
        if (r < 0) return fault("the dressing");
        if (r == 1) {
            snprintf(b, sizeof(b), "ViceMenu: uniforms: %s on after %.1f s (look id %08X)", g_job.name.c_str(),
                     static_cast<double>(now - g_job.t0) / 1000.0, g_job.id);
            logLine(b);
            if (!g_ownLook && g_job.queue.empty()) {
                // pieces worn over the look go on again after it
                g_job.queue = g_worn;
            }
            return finish("Uniforms: " + g_job.name + " on");
        }
        g_job.nextTry = now + 250;
        if (now - g_job.t0 > 10000) {
            snprintf(b, sizeof(b), "ViceMenu: uniforms: %s not on after 10 s (%s)", g_job.name.c_str(), r == 2 ? "files not in" : "not taken");
            logLine(b);
            return finish("Uniforms: the look did not go on (" + std::string(r == 2 ? "its files did not load" : "the game did not take it") + ")");
        }
        return;
    }
    // kind 2: a piece
    if (!g_job.id) {  // no key yet: build it, pinning a kit first when the game does not know the piece
        const int k = sehKeyPack(g_base, g_job.piece.item, static_cast<uint32_t>(g_job.body), g_job.piece.pack, &g_job.key);
        if (k < 0) return fault("the key builder");
        if (k == 1) { g_job.id = g_job.piece.item; g_job.until = now + 6000; return; }
        if (now >= g_job.nextAsk) {
            g_job.nextAsk = now + 1000;
            const uint64_t model = g_job.piece.pin[g_job.pinAt % 2] ? g_job.piece.pin[g_job.pinAt % 2] : g_job.piece.pin[0];
            if (!model) return finish("Uniforms: " + g_job.name + " - the game has no such piece for this body");
            if (askPin(model) < 0) return;
            if ((now - g_job.t0) > 3000) ++g_job.pinAt;
        }
        if (now >= g_job.until) return finish("Uniforms: " + g_job.name + " - its NPC kit did not load (try near a town)");
        return;
    }
    const int in = vharmour::sehResident(g_base, &g_job.key);
    if (in < 0) return fault("the resident check");
    if (in == 1) {
        uint64_t low = 0;
        uint32_t high = 0;
        memcpy(&low, g_job.key.b, 8);
        memcpy(&high, g_job.key.b + 8, 4);
        const BOOL worn = vh::invoke<BOOL>(vharmour::kWearPiece, p, low, high, TRUE);
        snprintf(b, sizeof(b), "ViceMenu: uniforms: piece %08X pack %08X -> %s", g_job.piece.item, g_job.piece.pack, worn ? "on" : "refused");
        logLine(b);
        if (worn) {
            bool known = false;
            for (const Worn& w : g_worn) known = known || (w.item == g_job.piece.item && w.pack == g_job.piece.pack);
            if (!known) g_worn.push_back(g_job.piece);
        }
        return finish(worn ? "Uniforms: " + g_job.name + " on" : "Uniforms: the game refused " + g_job.name);
    }
    if (now >= g_job.until) return finish("Uniforms: " + g_job.name + " did not load within 6 s");
    if (now < g_job.nextAsk) return;
    g_job.nextAsk = now + 1000;
    const int asked = vharmour::sehRequest(g_base, &g_job.key);
    if (asked < 0) return fault("the request");
}

// Every frame: the job; every 3 s the kits of worn pieces asked for again; after a load the kept look and pieces again.
void tick() {
    tickJob();
    static ULONGLONG nextPin = 0, reapplyAt = 0, nextBody = 0;
    static Ped lastPed;
    static bool sawLoad = false;
    static int lastMale = -1;
    const ULONGLONG now = GetTickCount64();
    if (now >= nextBody) {  // the piece row lists your body's pieces: refreshed when that changes
        nextBody = now + 2000;
        const int male = PED::IS_PED_MALE(me()) ? 1 : 0;
        if (male != lastMale) { lastMale = male; refreshPieces(); }
    }
    if (g_state > 0 && now >= nextPin && !g_worn.empty()) {
        nextPin = now + 3000;
        for (const Worn& w : g_worn) if (w.pin[0]) askPin(w.pin[0]);
    }
    if (!g_keep) return;
    const Ped p = me();
    if (DLC::GET_IS_LOADING_SCREEN_ACTIVE()) { sawLoad = true; reapplyAt = 0; return; }
    if (p != lastPed || sawLoad) {
        lastPed = p;
        sawLoad = false;
        if (g_keptDonor || !g_worn.empty()) reapplyAt = now + 5000;
    }
    if (!reapplyAt || now < reapplyAt || g_job.kind) return;
    reapplyAt = 0;
    if (!p.valid() || ENTITY::IS_ENTITY_DEAD(p)) return;
    logLine("ViceMenu: uniforms: a load or a new character - putting the kept look and pieces on again");
    if (g_keptDonor) {
        startLook(g_keptDonor, g_keptIndex, "kept look", true);  // its finish queues the pieces
    } else if (!g_worn.empty()) {
        std::vector<Worn> rest(g_worn.begin() + 1, g_worn.end());
        if (startPiece(g_worn.front(), true)) g_job.queue = std::move(rest);
    }
}
}  // namespace vhuni
