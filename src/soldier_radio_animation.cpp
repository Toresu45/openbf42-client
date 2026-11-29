// SPDX-License-Identifier: GPL-3.0-or-later
#include "soldier_radio_animation.hpp"
#include <array>
namespace bf {
std::optional<SoldierRadioAnimation> soldierRadioAnimation(const std::string& language,unsigned message) {
    struct Row {unsigned message,voice;int sign;const char* locale;std::array<const char*,5> symbols;};
    // Original executable constants; raw jump-table targets/address-forming
    // instructions and all string bytes checked by recover_soldier_radio_constants.py.
    static const Row rows[]={
        {29,0,-1,"RADIO_LOCAL_DEFENDING",{{"i_eoimie","ieoimie","ieo_oime","ieoi;mio-e","ie;OOemi"}}},
        {30,1,-1,"RADIO_LOCAL_ATTACKING",{{"iei","ie_ie_","ieo;io","iEI","oeOOIEIEM-"}}},
        {31,3,5,"RADIO_LOCAL_ROGER",{{"eoie","oie","ei","Oie","oe"}}},
        {32,2,6,"RADIO_LOCAL_NEGATIVE",{{"eie","o","ie","ei","ei"}}},
        {36,4,0,"RADIO_LOCAL_WAIT",{{"eie","ie","oeI","EI__ieiooe;_","EI"}}},
        {37,19,-1,"RADIO_LOCAL_FIRE",{{"IEO","IEO","iEO","IO--IO","IMO"}}},
        {38,18,0,"RADIO_LOCAL_HOLD_FIRE",{{"O;ieo","O;ieo","EMIEO","OMEIE","EI"}}},
        {39,9,3,"RADIO_LOCAL_FIRE_IN_HOLE",{{"IE-OEIOOOOO;-","IEOEIOOOOO;-","IEOEIO","IEO;-OEIO","IEO;OI"}}},
        {40,20,2,"RADIO_LOCAL_MEDIC",{{"MIMI","MIMI","MIMI","Eim_;i_om_iioie_","EMI"}}},
        {41,10,-1,"RADIO_LOCAL_TAKE_COVER",{{"IOMOE","IMOE","OEIEI","IEMIO","IEO"}}},
        {42,12,-1,"RADIO_LOCAL_BAIL_OUT",{{"IEIO","IEO","EIMEIOEO","IOEI","ieO"}}},
        {43,14,-1,"RADIO_LOCAL_COVER_ME",{{"IOE","oe","IEOE","IEOE","imO"}}},
        {44,15,4,"RADIO_LOCAL_HOLD_POSITION",{{"OE-I-OMIE","oeiOMIE","oeieMIo","oeioMIE","IMOEI"}}},
        {45,16,-1,"RADIO_LOCAL_GO_FOR_ENEMY_FLAG",{{"oeomIE","oemie","imeieoe","Omi_eimin","IEO;OEI"}}},
        {46,17,-1,"RADIO_LOCAL_FALL_BACK",{{"OEI","OEI","ioE","IEOEE-","IEO"}}},
        {47,7,-1,"RADIO_LOCAL_STICK_TOGETHER",{{"ieoi","ie_eoei","ieo;miE","IE-EOEIEII-","IE-I"}}},
        {48,6,1,"RADIO_LOCAL_FOLLOW_ME",{{"EOME","EOME","EIMO","EOME","IEOE"}}},
        {49,5,-1,"RADIO_LOCAL_GO",{{"EMO-EMO;EMO","eo","eiO","ei_EO","EOI"}}},
        {51,8,-1,"RADIO_LOCAL_GET_IN",{{"ieoi","im_eoieoe","ieoi","EOIOE","IE-I"}}},
        {52,11,-1,"RADIO_LOCAL_CHECK_YOUR_SIX",{{"IOMOE","IEOEO;-IMOE","IOMOE","IOE","IEO-"}}},
        {53,13,-1,"RADIO_LOCAL_ABANDON_SHIP",{{"IEIO","IEO","IEIO","IOEI","ieO-"}}},
        {54,21,-1,"RADIO_LOCAL_NEED_REPAIRS",{{"MIMI","MIMI","MIMI","MIMI","EMI-"}}},
    };
    const unsigned index=language=="English"?1:language=="Russian"?2:language=="German"?3:language=="Japanese"?4:0;
    for(const auto& row:rows)if(row.message==message)return SoldierRadioAnimation{row.voice,row.sign,row.locale,row.symbols[index]};
    return {};
}
}
