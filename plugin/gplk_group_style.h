/** Categorical residual styles, independent of PTA flag conventions.
 * Users choose marker flags and explicitly map subbands to broad families.
 * No frequency rounding or flag-name guessing changes an observing system.
 * Only presentation is owned here; observations and fit state are borrowed.
 * Distributed under TEMPO2's GPLv3-or-later licence. */
#ifndef TEMPO2_GPLK_GROUP_STYLE_H
#define TEMPO2_GPLK_GROUP_STYLE_H
#include <map>
#include <set>
#include <sstream>
#include "gplk_giza.h"

static std::string gplkMarkerMode="@colour";
static bool gplkMarkerExplicit=false, gplkMarkerRulesExplicit=false;
static std::vector<std::pair<std::string,std::string> > gplkMarkerRules;

static bool gplkSetMarkerMode(const std::string &input) {
    std::string mode=input;
    if (mode=="group") mode="@colour";
    if (mode=="single") mode="@single";
    if (mode=="observatory") mode="@site";
    if (mode!="@colour" && mode!="@single") {
        std::istringstream list(mode); std::string flag; unsigned int count=0;
        if (mode.empty() || mode[mode.size()-1]==',') return false;
        while (std::getline(list,flag,',')) {
            if (flag!="@site" && (flag.size()<2 || flag[0]!='-' ||
                flag.find_first_of(" \t\r\n")!=std::string::npos)) return false;
            ++count;
        }
        if (!count) return false;
    }
    gplkMarkerMode=mode; return true;
}
static bool gplkAddMarkerRule(const std::string &rule) {
    const std::size_t equals=rule.find('=');
    if (equals==0 || equals==std::string::npos || equals+1==rule.size()) return false;
    gplkMarkerRules.push_back(std::make_pair(rule.substr(0,equals),rule.substr(equals+1)));
    return true;
}
// Portable, case-sensitive glob matching. '*' and '?' are the only metacharacters.
static bool gplkMarkerMatches(const std::string &pattern,const std::string &value) {
    std::size_t p=0,v=0,star=std::string::npos,retry=0;
    while (v<value.size()) {
        if (p<pattern.size() && (pattern[p]=='?' || pattern[p]==value[v])) { ++p; ++v; }
        else if (p<pattern.size() && pattern[p]=='*') { star=p++; retry=v; }
        else if (star!=std::string::npos) { p=star+1; v=++retry; }
        else return false;
    }
    while (p<pattern.size() && pattern[p]=='*') ++p;
    return p==pattern.size();
}
static std::string gplkMarkerFamily(const observation &o,const std::string &group) {
    std::string value;
    if (gplkMarkerMode=="@colour") value=group;
    else if (gplkMarkerMode=="@single") value="All observations";
    else {
        std::istringstream list(gplkMarkerMode); std::string flag;
        while (std::getline(list,flag,',')) {
            std::string part=flag=="@site" ? o.telID : "(missing "+flag+")";
            for (int k=0;k<o.nFlags;++k) if (flag==o.flagID[k]) part=o.flagVal[k];
            if (!value.empty()) value+=" / ";
            value+=part;
        }
    }
    for (unsigned int i=0;i<gplkMarkerRules.size();++i)
        if (gplkMarkerMatches(gplkMarkerRules[i].first,value)) return gplkMarkerRules[i].second;
    return value;
}
struct GplkGroupStyle {
    int group,marker,colourOrdinal;
    std::string family;
    GplkGroupStyle(int g=0,const std::string &f=""):group(g),marker(16),colourOrdinal(0),family(f) {}
    // Keep below the dedicated UI/overlay indices (256+). Native Giza 1.5 has
    // a finite colour table. Reuse colours across different shapes, not within
    // a shape, until its 224 available colours are exhausted.
    int colour() const { return 32+colourOrdinal%224; }
    static int symbol(int family) {
        // Native Giza 17 is a tiny dot. Use full-size shapes, including its
        // filled octagon/triangle/pentagon symbols (-N means an N-gon).
        static const int symbols[]={16,-8,-3,4,5,2,-5,18};
        return symbols[family%8];
    }
};

// Giza's filled polygons are about twice the width of its square glyph. Match
// their footprint so choosing a family does not hide nearby TOAs/error bars.
static void gplkDrawGroupPoints(int n,const float *x,const float *y,int symbol) {
    const float scale=symbol<0 ? .55f : symbol==18 ? .8f : 1.0f;
    float height; giza_get_character_height_float(&height);
    if (scale!=1) giza_set_character_height_float(height*scale);
    gplkDrawPoints(n,x,y,symbol);
    if (scale!=1) giza_set_character_height_float(height);
}

// Palette-derived variations: the first six colours come from the selected
// scheme. Further entries rotate its hues, with theme-appropriate lightness.
// RGB de-duplication below ensures indices do not merely hide repeated colours.
static unsigned int gplkGroupRGB(int ordinal) {
    double r,g,b; giza_get_colour_representation(2+ordinal%6,&r,&g,&b);
    if (ordinal<6) return (int(r*255+.5)<<16)|(int(g*255+.5)<<8)|int(b*255+.5);
    const double hi=std::max(r,std::max(g,b)),lo=std::min(r,std::min(g,b)),d=hi-lo;
    double hue=d==0 ? 0 : hi==r ? (g-b)/d : hi==g ? 2+(b-r)/d : 4+(r-g)/d;
    hue=std::fmod(hue/6+1+(ordinal/6)*.3819660112501051,1.0)*6;
    const double saturation=.52+.12*((ordinal/6)%3);
    const double value=gplkTheme==GPLK_LIGHT ? .66+.07*((ordinal/18)%3) : .92-.06*((ordinal/18)%3);
    const double chroma=value*saturation,x=chroma*(1-std::fabs(std::fmod(hue,2.0)-1)),m=value-chroma;
    r=g=b=0;
    if (hue<1) { r=chroma; g=x; } else if (hue<2) { r=x; g=chroma; }
    else if (hue<3) { g=chroma; b=x; } else if (hue<4) { g=x; b=chroma; }
    else if (hue<5) { r=x; b=chroma; } else { r=chroma; b=x; }
    return (int((r+m)*255+.5)<<16)|(int((g+m)*255+.5)<<8)|int((b+m)*255+.5);
}
#endif
