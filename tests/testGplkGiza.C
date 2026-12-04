// Headless integration checks using the real native Giza library.
// Parse gtest before Xlib's legacy None macro enters the translation unit.
#include <gtest/gtest.h>
#include <src/gtest_main.cc>
#include "../plugin/gplk_giza.h"
#include "../plugin/gplk_spectrum.h"
#include "../plugin/gplk_overlays.h"
#include "../plugin/gplk_ui.h"
#include <memory>

static bool near(float a, float b) { return std::fabs(a - b) < 1e-4f; }

#define CHECK(condition) do { if (!(condition)) { \
    std::fprintf(stderr, "testGplkGiza:%d: %s\n", __LINE__, #condition); \
    gplkCloseDevices(); return 1; } } while (0)

static int checkNativeGiza()
{
    CHECK(gplkOpenDevice("testGplkGiza.svg/svg", 1, 1));
    CHECK(!giza_device_has_cursor());
    gplkSetAspect(0.8f);
    float width, height;
    giza_get_paper_size_float(GIZA_UNITS_INCHES, &width, &height);
    CHECK(width > 0 && std::fabs(height / width - 0.8f) < 0.01f);
    gplkSetAspect(0); // device dimensions must remain valid

    CHECK(gplkSetNamedColour(0, "white"));
    CHECK(gplkSetNamedColour(1, "black"));
    CHECK(gplkSetNamedColour(2, "#123456"));
    float r, g, b;
    giza_get_colour_representation_float(2, &r, &g, &b);
    CHECK(near(r, 18.0f/255) && near(g, 52.0f/255) && near(b, 86.0f/255));
    CHECK(!gplkSetNamedColour(2, "not-a-colour"));
    giza_get_colour_representation_float(2, &r, &g, &b);
    CHECK(near(r, 18.0f/255)); // invalid names must preserve the existing colour

    gplkSetFont(3);
    giza_begin_buffer();
    giza_draw_background();
    giza_set_viewport_float(0.2f, 0.9f, 0.25f, 0.8f);
    giza_set_window_float(-10, 30, -2, 6);
    float x1, x2, y1, y2, sx1, sx2, sy1, sy2;
    gplkGetViewportPixels(&x1, &x2, &y1, &y2);
    gplkGetSurfaceSize(GIZA_UNITS_PIXELS, &sx1, &sx2, &sy1, &sy2);
    CHECK(near(x1 / sx2, 0.2f) && near(x2 / sx2, 0.9f));
    CHECK(near(y1 / sy2, 0.25f) && near(y2 / sy2, 0.8f));
    giza_get_window_float(&x1, &x2, &y1, &y2);
    CHECK(near(x1, -10) && near(x2, 30) && near(y1, -2) && near(y2, 6));
    float chx, chy;
    giza_get_character_size_float(GIZA_UNITS_WORLD, &chx, &chy);
    CHECK(chx > 0 && chy > 0);
    const float literalWidth=gplkLiteralText(0,0,"backend_01",false);
    CHECK(literalWidth>0 && literalWidth<15); // must fit this 40-world-unit window
    giza_box_float("BCNST", 0, 0, "BCNST", 0, 0);
    // The secondary axis needs explicit tick options in native Giza.
    giza_axis_float("NTS", 30, -2, 30, 6, -0.2f, 0.6f, 0, 0, 0.5f, 0, 0.5f, 0, 0);
    giza_label("Epoch", "Residual (\\gms)", "Native Giza gplk");
    const float x[] = {0, 10, 20}, y[] = {0, 3, 1};
    const float lo[] = {-0.2f, 2.8f, 0.8f}, hi[] = {0.2f, 3.2f, 1.2f};
    giza_set_colour_index(2);
    gplkDrawPoints(3, x, y, 16);
    int buffering=0;
    giza_get_buffering(&buffering);
    CHECK(buffering!=0); // point batches must not prematurely present a frame
    giza_error_bars_vert_float(3, x, lo, hi, 1);
    giza_end_buffer();
    gplkCloseDevices();

    FILE *svg = std::fopen("testGplkGiza.svg", "rb");
    CHECK(svg != NULL);
    std::fseek(svg, 0, SEEK_END);
    const long size = std::ftell(svg);
    std::fclose(svg);
    CHECK(size > 1000);
    GplkSpectrum dummy; std::string saveError;
    CHECK(!gplkWriteSpectrum(dummy,GPLK_SPECTRUM_GLS,2,"testGplkGiza.svg",saveError));
    svg=std::fopen("testGplkGiza.svg","rb"); CHECK(svg!=NULL);
    std::fseek(svg,0,SEEK_END); CHECK(std::ftell(svg)==size); std::fclose(svg);
    std::remove("testGplkGiza.svg");

    CHECK(gplkOpenDevice("/null", 2, 2));
    int column, row;
    giza_get_panel(&column, &row);
    CHECK(column == 1 && row == 1);
    float cx = 7, cy = 9;
    char key = 'x';
    CHECK(!gplkReadBand(GIZA_BAND_NONE, 0, 0, 0, &cx, &cy, &key));
    CHECK(key == 'q' && cx == 7 && cy == 9);
    gplkCloseDevices();
    return 0;
}

TEST(testGplkGiza, nativeRenderer)
{
    EXPECT_EQ(checkNativeGiza(), 0);
}

#ifdef HAVE_GPLK_X11_RESIZE
struct GplkTestResizeRequest {
    Display *display; Window window; unsigned int width,height;
};
static void *resizeAfterInputStarts(void *arg)
{
    GplkTestResizeRequest &r=*static_cast<GplkTestResizeRequest *>(arg);
    usleep(120000);
    // Only change window geometry: no pointer motion, key or button events.
    XResizeWindow(r.display,r.window,r.width,r.height); XSync(r.display,False);
    return 0;
}
static int checkX11Resize()
{
    CHECK(gplkOpenDevice("/xw",1,1));
    int parent; giza_get_device_id(&parent);
    CHECK(GplkX11Resize::instance().windowFor(parent)!=0);
    // Exercise both main and child devices, then the restored main device.
    for (int device=0;device<3;++device) {
        if (device==1) CHECK(gplkOpenDevice("/xw",1,1));
        if (device==2) { gplkCloseDevice(); giza_select_device(parent); }
        int id; giza_get_device_id(&id);
        const Window window=GplkX11Resize::instance().windowFor(id);
        CHECK(window!=0);
        Display *control=XOpenDisplay(0); CHECK(control!=NULL);
        giza_change_page();
        for (int step=0;step<4;++step) {
            // Finish any ConfigureNotify from opening/initial paper settings.
            usleep(80000);
            float w,h;
            if (GplkX11Resize::instance().take(id,w,h)) {
                giza_set_paper_size_float(GIZA_UNITS_PIXELS,w,h); giza_change_page();
            }
            giza_begin_buffer(); giza_draw_background();
            giza_set_viewport_float(.1f,.9f,.1f,.9f);
            giza_set_window_float(-10,30,-2,6);
            giza_box("BCNST",0,0,"BCNST",0,0); giza_end_buffer();
            float oldW,oldH; giza_get_paper_size_float(GIZA_UNITS_PIXELS,&oldW,&oldH);
            Window root; int x,y; unsigned int width,height,border,depth;
            CHECK(XGetGeometry(control,window,&root,&x,&y,&width,&height,&border,&depth));
            const int dx=step<2 ? 180 : -180, dy=step%2 ? 100 : -100;
            GplkTestResizeRequest request={control,window,width+dx,height+dy};
            pthread_t thread; CHECK(pthread_create(&thread,0,resizeAfterInputStarts,&request)==0);
            float px=0,py=0; char key='?';
            const bool ok=gplkReadEvent(&px,&py,&key);
            pthread_join(thread,0);
            CHECK(ok && key==0); // resize is never the reload/refit 'r'
            float x1,x2,y1,y2; giza_get_window_float(&x1,&x2,&y1,&y2);
            CHECK(near(x1,-10) && near(x2,30) && near(y1,-2) && near(y2,6));
            giza_change_page();
            giza_get_paper_size_float(GIZA_UNITS_PIXELS,&w,&h);
            CHECK(std::fabs(w-oldW-dx)<2 && std::fabs(h-oldH-dy)<2);
            GplkLayout layout; layout.update(w,h,20);
            CHECK(near(layout.width,w) && near(layout.height,h));
        }
        XCloseDisplay(control);
    }
    gplkCloseDevices();
    CHECK(GplkX11Resize::instance().windowFor(parent)==0);
    // Reopening after closing all devices must restart the observer cleanly.
    CHECK(gplkOpenDevice("/xw",1,1));
    int id; giza_get_device_id(&id);
    CHECK(GplkX11Resize::instance().windowFor(id)!=0);
    gplkCloseDevices();
    return 0;
}
TEST(testGplkGiza, x11ResizeWithoutPointerMotion)
{
    // Desktop regression is opt-in; ordinary make check remains headless.
    if (std::getenv("GPLK_TEST_X11_RESIZE")) EXPECT_EQ(checkX11Resize(),0);
}
#endif

TEST(testGplkGiza, responsiveLayoutAndLargeFlagGroups)
{
    GplkLayout small,wide,tall;
    small.update(700,620,35); wide.update(1500,620,35); tall.update(700,1200,35);
    EXPECT_GT(wide.columns,small.columns);
    EXPECT_GT(tall.visibleRows,small.visibleRows);
    EXPECT_GT((wide.plot.right-wide.plot.left)*wide.width,
              (small.plot.right-small.plot.left)*small.width);
    EXPECT_GT((tall.plot.top-tall.plot.bottom)*tall.height,
              (small.plot.top-small.plot.bottom)*small.height);
    EXPECT_LT(small.jumps.top,small.bottom.top);
    EXPECT_LT(small.bottom.top,small.plot.bottom);
    EXPECT_LT(small.plot.top,small.top.bottom);
    EXPECT_LT(small.plot.right,small.colours.left);
    EXPECT_GE(small.colours.bottom,small.bottom.top);

    std::auto_ptr<pulsar> p(new pulsar());
    std::vector<observation> observations(151);
    p->nobs=observations.size(); p->obsn=&observations[0];
    for (int i=0;i<150;++i) {
        observations[i].nFlags=2;
        std::strcpy(observations[i].flagID[0],"-backend");
        std::sprintf(observations[i].flagVal[0],"backend_%d",i);
        std::strcpy(observations[i].flagID[1],"-selectAll");
        std::strcpy(observations[i].flagVal[1],"off");
    }
    GplkColourGroups colours; colours.mode="-backend"; colours.rebuild(*p);
    ASSERT_EQ(colours.values.size(),151u); // includes missing-flag observations
    EXPECT_EQ(colours.values.back(),"(missing)");
    EXPECT_NE(colours.group[0],colours.group[149]);
    EXPECT_EQ(colours.group[150],150);
    const int ids[]={149,0,150};
    colours.groupPositions(3,ids);
    ASSERT_EQ(colours.plotGroups[149].size(),1u);
    EXPECT_EQ(colours.plotGroups[149][0],0); // display positions differ from observation IDs
    EXPECT_EQ(colours.plotGroups[0][0],1);
    EXPECT_EQ(colours.plotGroups[150][0],2);
    EXPECT_EQ(std::count(colours.choices.begin(),colours.choices.end(),"-backend"),1);
    EXPECT_EQ(std::count(colours.choices.begin(),colours.choices.end(),"-selectAll"),0);
    for (unsigned int i=0;i<colours.values.size();++i) {
        EXPECT_GE(GplkColourGroups::colour(i),2);
        EXPECT_LE(GplkColourGroups::colour(i),12);
    }
    p->nJumps=1;
    std::strcpy(p->jumpStr[1],"-backend backend_0");
    GplkUiState ui; ui.rebuild(*p,colours);
    ASSERT_EQ(ui.jumps.size(),1u); // jump buttons exclude color legend entries
    ASSERT_EQ(ui.legend.size(),151u);
    gplkLayout.update(1200,800,ui.jumps.size());
    const GplkRect selector=gplkColourSelector();
    char key='A'; bool grow=false;
    EXPECT_TRUE(gplkHandleUi((selector.left+selector.right)/2,(selector.bottom+selector.top)/2,
                            key,*p,colours,ui,grow));
    EXPECT_TRUE(ui.dropdown);
    EXPECT_EQ(p->fitJump[1],0); // right-panel clicks cannot toggle jumps
    ui.dropdown=false;
    const GplkRect jump=gplkFooterCell(0);
    key='A';
    EXPECT_TRUE(gplkHandleUi((jump.left+jump.right)/2,
                            (jump.bottom+jump.top)/2*gplkLayout.bottom.top,
                            key,*p,colours,ui,grow));
    EXPECT_EQ(p->fitJump[1],1);
    EXPECT_EQ(colours.mode,"-backend"); // bottom clicks cannot change grouping
}

// Presentation grouping must work without assuming any PTA flag convention.
class GplkMarkerTest : public ::testing::Test {
    GplkTheme theme; GplkPalette palette;
protected:
    virtual void SetUp() {
        theme=gplkTheme; palette=gplkPalette;
        gplkMarkerMode="@colour"; gplkMarkerRules.clear();
    }
    virtual void TearDown() {
        gplkCloseDevices(); gplkTheme=theme; gplkPalette=palette;
        gplkMarkerMode="@colour"; gplkMarkerRules.clear();
    }
};
static void markerFlag(observation &o,const char *flag,const char *value) {
    std::strcpy(o.flagID[o.nFlags],flag); std::strcpy(o.flagVal[o.nFlags],value); ++o.nFlags;
}
TEST_F(GplkMarkerTest, backendBandFamiliesAndStableStyles) {
    std::auto_ptr<pulsar> p(new pulsar()); std::vector<observation> o(5);
    p->nobs=o.size(); p->obsn=&o[0];
    for (int i=0;i<5;++i) {
        char label[64]; std::sprintf(label,"system_%d",i);
        markerFlag(o[i],"-sys",label);
        markerFlag(o[i],"-arbitraryFrontend",i<2 ? "L" : "S");
        markerFlag(o[i],"-arbitraryBackend",i<4 ? "A" : "B");
    }
    ASSERT_TRUE(gplkSetMarkerMode("-arbitraryFrontend,-arbitraryBackend"));
    GplkColourGroups c; c.mode="-sys"; c.rebuild(*p);
    ASSERT_EQ(c.styles.size(),5u);
    const GplkGroupStyle a=c.styles[c.style[0]],b=c.styles[c.style[1]],d=c.styles[c.style[2]],e=c.styles[c.style[4]];
    EXPECT_EQ(a.marker,b.marker); EXPECT_NE(a.colour(),b.colour());
    EXPECT_NE(a.marker,d.marker); EXPECT_NE(d.marker,e.marker);
    EXPECT_EQ(a.family,"L / A");
    // Sorting/reloading the same observations must not reassign appearances.
    std::swap(o[0],o[4]); GplkColourGroups reordered; reordered.mode="-sys"; reordered.rebuild(*p);
    EXPECT_EQ(reordered.styles[reordered.style[4]].marker,a.marker);
    EXPECT_EQ(reordered.styles[reordered.style[4]].colour(),a.colour());
    const int ids[]={4,0,3}; reordered.groupPositions(3,ids);
    unsigned int positions=0;
    for (unsigned int i=0;i<reordered.plotGroups.size();++i) positions+=reordered.plotGroups[i].size();
    EXPECT_EQ(positions,3u); // points are partitioned once, including zoomed order
}
TEST_F(GplkMarkerTest, combinedSystemFlagsAndExplicitSubbandRules) {
    std::auto_ptr<pulsar> p(new pulsar()); std::vector<observation> o(4);
    p->nobs=o.size(); p->obsn=&o[0];
    markerFlag(o[0],"-sys","ScopeA_BackendX_L_sb0");
    markerFlag(o[1],"-sys","ScopeA_BackendX_L_sb1");
    markerFlag(o[2],"-sys","ScopeA_BackendX_S_sb0");
    // Equal/matching frequencies never silently define a broad observing band.
    o[0].freq=o[1].freq=o[2].freq=o[3].freq=1400;
    ASSERT_TRUE(gplkSetMarkerMode("-sys"));
    ASSERT_TRUE(gplkAddMarkerRule("ScopeA_BackendX_L_sb*=ScopeA_BackendX_L"));
    EXPECT_TRUE(gplkMarkerMatches("*_sb?","ScopeA_BackendX_L_sb1"));
    EXPECT_FALSE(gplkMarkerMatches("*_sb?","ScopeA_BackendX_L_sb12"));
    EXPECT_FALSE(gplkMarkerMatches("scopeA*","ScopeA_BackendX_L_sb1"));
    EXPECT_FALSE(gplkAddMarkerRule("missing-equals"));
    EXPECT_FALSE(gplkAddMarkerRule("=empty")); EXPECT_FALSE(gplkSetMarkerMode("-f,,subband"));
    GplkColourGroups c; c.mode="-sys"; c.rebuild(*p);
    EXPECT_EQ(c.styles[c.style[0]].marker,c.styles[c.style[1]].marker);
    EXPECT_NE(c.styles[c.style[0]].colour(),c.styles[c.style[1]].colour());
    EXPECT_NE(c.styles[c.style[0]].marker,c.styles[c.style[2]].marker);
    EXPECT_EQ(c.styles[c.style[3]].family,"(missing -sys)");
    GplkUiState ui; ui.rebuild(*p,c); ASSERT_EQ(ui.legend.size(),4u);
    for (unsigned int i=0;i<c.styles.size();++i) {
        EXPECT_EQ(ui.legend[i].marker,c.styles[i].marker);
        EXPECT_EQ(ui.legend[i].colour,c.styles[i].colour());
    }
    // A broad colour group spanning several backends has separate legend rows.
    c.mode="@site"; c.rebuild(*p); ui.rebuild(*p,c);
    EXPECT_EQ(c.values.size(),1u); EXPECT_EQ(ui.legend.size(),3u);
    EXPECT_EQ(ui.legend[0].colour,ui.legend[1].colour);
    EXPECT_NE(ui.legend[0].marker,ui.legend[1].marker);
    EXPECT_NE(ui.legend[0].label.find(" | "),std::string::npos);
}
TEST_F(GplkMarkerTest, uniqueLargeGroupCombinationsAndThemeColours) {
    std::auto_ptr<pulsar> p(new pulsar()); std::vector<observation> o(151);
    p->nobs=o.size(); p->obsn=&o[0];
    for (int i=0;i<151;++i) {
        char name[32]; std::sprintf(name,"group_%03d",i); markerFlag(o[i],"-arbitrary",name);
    }
    GplkColourGroups c; c.mode="-arbitrary"; c.rebuild(*p);
    std::set<std::pair<int,int> > pairs;
    for (unsigned int i=0;i<c.styles.size();++i) pairs.insert(std::make_pair(c.styles[i].colour(),c.styles[i].marker));
    EXPECT_EQ(pairs.size(),c.styles.size());
    ASSERT_TRUE(gplkOpenDevice("/null",1,1));
    // Also stress 224 subbands sharing one marker, including all palette variants.
    c.styles.resize(224);
    for (int i=0;i<224;++i) c.styles[i].colourOrdinal=i;
    for (int theme=0;theme<2;++theme) for (int palette=0;palette<3;++palette) {
        gplkTheme=static_cast<GplkTheme>(theme); gplkPalette=static_cast<GplkPalette>(palette);
        gplkApplyTheme(); c.applyStyleColours(); std::set<unsigned int> rgb;
        for (int i=0;i<224;++i) {
            double r,g,b; giza_get_colour_representation(32+i,&r,&g,&b);
            EXPECT_GE(r,0); EXPECT_LE(r,1); EXPECT_GE(g,0); EXPECT_LE(g,1); EXPECT_GE(b,0); EXPECT_LE(b,1);
            rgb.insert((int(r*255+.5)<<16)|(int(g*255+.5)<<8)|int(b*255+.5));
        }
        EXPECT_EQ(rgb.size(),224u);
    }
}

TEST_F(GplkMarkerTest, markerDropdownPreservesColourGroupsAndFitFlags) {
    std::auto_ptr<pulsar> p(new pulsar()); std::vector<observation> o(2);
    p->nobs=o.size(); p->obsn=&o[0]; p->nJumps=1; p->fitJump[1]=1;
    markerFlag(o[0],"-sys","subband0"); markerFlag(o[1],"-sys","subband1");
    markerFlag(o[0],"-backend","shared"); markerFlag(o[1],"-backend","shared");
    GplkColourGroups c; c.mode="-sys"; c.rebuild(*p); GplkUiState ui;
    ASSERT_TRUE(gplkOpenDevice("testGplkMarkerControls.svg/svg",1,1)); gplkSetFont(1);
    gplkLayout.update(1200,900,1);
    const GplkRect selector=gplkColourSelector(1); bool grow=false; char key='A';
    ASSERT_TRUE(gplkHandleUi((selector.left+selector.right)/2,(selector.bottom+selector.top)/2,key,*p,c,ui,grow));
    EXPECT_TRUE(ui.dropdown); EXPECT_EQ(ui.dropdownKind,1);
    const int selected=std::find(c.markerChoices.begin(),c.markerChoices.end(),"-backend")-c.markerChoices.begin();
    ASSERT_LT(selected,int(c.markerChoices.size()));
    const int rows=gplkDropdownRows(1); ui.dropdownPage=selected/rows;
    const int n=std::min(rows,int(c.markerChoices.size())-ui.dropdownPage*rows);
    const GplkRect box=gplkDropdownRect(n+(int(c.markerChoices.size())>rows ? 1 : 0),1);
    key='A';
    ASSERT_TRUE(gplkHandleUi((box.left+box.right)/2,box.top-(selected%rows+.5f)*24/gplkLayout.height,key,*p,c,ui,grow));
    EXPECT_FALSE(ui.dropdown); EXPECT_TRUE(grow); EXPECT_EQ(gplkMarkerMode,"-backend");
    EXPECT_EQ(c.mode,"-sys"); EXPECT_EQ(c.values.size(),2u); EXPECT_EQ(p->fitJump[1],1);
    EXPECT_EQ(c.styles[c.style[0]].marker,c.styles[c.style[1]].marker);
    EXPECT_NE(c.styles[c.style[0]].colour(),c.styles[c.style[1]].colour());
    giza_set_viewport(0,1,0,1); giza_set_window(0,1,0,1); giza_set_character_height(1);
    const std::string label=gplkFitLegendLabel("long_backend_band_and_subband_identifier",.15f);
    EXPECT_NE(label.find("..."),std::string::npos);
    EXPECT_LE(gplkLiteralText(0,0,label,false),.15f);
    const float mx=.1f,my=.1f;
    giza_begin_buffer(); gplkDrawGroupPoints(1,&mx,&my,-8);
    float height; int buffering;
    giza_get_character_height_float(&height); giza_get_buffering(&buffering);
    EXPECT_TRUE(near(height,1)); EXPECT_NE(buffering,0);
    giza_end_buffer();
    gplkCloseDevices(); std::remove("testGplkMarkerControls.svg");
}

TEST(testGplkGiza, fixedInstrumentCorrectionsAndJumpLabels)
{
    std::auto_ptr<pulsar> p(new pulsar());
    const char *lines[]={"-sys UWL_PDFB4 0 1", "-medusa_58925_jump 1 -2e-7 1",
                         "-medusa_58925_jump 2 -2e-7 1", "-sys 1 -2e-7 1",
                         "-group_jump 1 -2e-7 1", "-medusa_notmjd_jump 1 -2e-7 1",
                         "-pdfb4_59000_jump 1 3e-7 0", "-medusa_5892_jump 1 0 1"};
    p->nJumps=sizeof(lines)/sizeof(lines[0]);
    for (int i=1;i<=p->nJumps;++i) {
        std::strcpy(p->jumpStr[i],lines[i-1]); p->fitJump[i]=1;
    }
    p->jumpVal[2]=-2e-7; p->jumpValErr[2]=1e-8; p->jumpSAT[2]=1;
    EXPECT_EQ(gplkDescribeJump(lines[0]).label,"UWL_PDFB4");
    EXPECT_EQ(gplkDescribeJump(lines[1]).label,"medusa_58925_jump");
    EXPECT_EQ(gplkDescribeJump("-blahblah 1 8989.9898").label,"blahblah");
    EXPECT_EQ(gplkDescribeJump("-blahblah 1 8989.9898 0").label,"blahblah");
    EXPECT_EQ(gplkDescribeJump("-arbitrary_name 1 -2e-7 1").label,"arbitrary_name");
    EXPECT_EQ(gplkDescribeJump("-sys 1 -2e-7 1").label,"1");
    EXPECT_EQ(gplkDescribeJump("-g 1 -2e-7 1").label,"1");
    EXPECT_FALSE(gplkDescribeJump("-blahblah 1 8989.9898").correction);
    EXPECT_EQ(gplkDescribeJump("MJD 58000 59000 0 1").label,"MJD 58000..59000");
    EXPECT_TRUE(gplkDescribeJump(lines[1]).correction);
    EXPECT_TRUE(gplkDescribeJump(lines[6]).correction);
    for (int i=2;i<6;++i) EXPECT_FALSE(gplkDescribeJump(lines[i]).correction);
    EXPECT_FALSE(gplkDescribeJump(lines[7]).correction);
    EXPECT_EQ(gplkKeepCorrectionsFixed(p.get(),1),2);
    EXPECT_EQ(gplkKeepCorrectionsFixed(p.get(),1),0); // repeated fits cannot re-enable corrections
    EXPECT_EQ(p->fitJump[2],0); EXPECT_EQ(p->fitJump[7],0);
    EXPECT_EQ(p->fitJump[1],1); EXPECT_EQ(p->fitJump[4],1);
    EXPECT_EQ(p->jumpVal[2],-2e-7); EXPECT_EQ(p->jumpValErr[2],1e-8);
    EXPECT_EQ(p->jumpSAT[2],1); EXPECT_STREQ(p->jumpStr[2],lines[1]);
    GplkColourGroups colours; GplkUiState ui; ui.rebuild(*p,colours);
    ASSERT_EQ(ui.jumps.size(),unsigned(p->nJumps));
    EXPECT_TRUE(ui.jumps[1].fixed); EXPECT_FALSE(ui.jumps[1].active);
    EXPECT_FALSE(ui.jumps[0].fixed); EXPECT_TRUE(ui.jumps[0].active);
    gplkLayout.update(1200,800,ui.jumps.size());
    const GplkRect correction=gplkFooterCell(1);
    char key='A'; bool grow=false;
    EXPECT_TRUE(gplkHandleUi((correction.left+correction.right)/2,
                            (correction.bottom+correction.top)/2*gplkLayout.bottom.top,
                            key,*p,colours,ui,grow));
    EXPECT_EQ(p->fitJump[2],0); EXPECT_EQ(p->jumpVal[2],-2e-7);
    EXPECT_EQ(p->jumpValErr[2],1e-8);
    EXPECT_TRUE(gplkToggleJumpFit(*p,1)); EXPECT_EQ(p->fitJump[1],0);
    EXPECT_TRUE(gplkToggleJumpFit(*p,1)); EXPECT_EQ(p->fitJump[1],1);
    EXPECT_FALSE(gplkToggleJumpFit(*p,0)); EXPECT_FALSE(gplkToggleJumpFit(*p,p->nJumps+1));
    // A file reload can restore the trailing fit=1; the next fit locks it again.
    p->fitJump[2]=1;
    EXPECT_EQ(gplkKeepCorrectionsFixed(p.get(),1),1);
    EXPECT_EQ(p->jumpVal[2],-2e-7);
}

TEST(testGplkGiza, noiseDelaysAndUncertainties)
{
    std::auto_ptr<pulsar> p(new pulsar());
    observation o[2] = {};
    p->nobs=2; p->obsn=o;
    o[0].TNRedSignal=1e-6; o[0].TNRedErr=0.2e-6;
    o[0].TNDMSignal=2e-6; o[0].TNDMErr=0.3e-6;
    o[0].TNChromSignal=-0.5e-6; o[0].TNChromErr=0.1e-6;
    o[0].residual=4e-6; o[0].toaErr=2;
    // Absent model fields can contain arbitrary values; never read them.
    EXPECT_FALSE(gplkNoiseAvailable(*p,GPLK_NOISE_TOTAL));
    EXPECT_EQ(gplkNoiseValue(*p,o[0],GPLK_NOISE_TOTAL),0);
    p->TNRedAmp=-13; p->TNRedGam=4;
    p->TNDMAmp=-14; p->TNDMGam=3;
    p->TNChromAmp=-14; p->TNChromGam=3; p->TNChromIdx=4;
    EXPECT_TRUE(gplkNoiseAvailable(*p,GPLK_NOISE_RED));
    EXPECT_NEAR(gplkNoiseValue(*p,o[0],GPLK_NOISE_TOTAL),2.5e-6,1e-18);
    EXPECT_NEAR(gplkNoiseValue(*p,o[0],GPLK_NOISE_CLEAN),1.5e-6,1e-18);
    EXPECT_NEAR(gplkNoiseUncertainty(*p,o[0],GPLK_NOISE_DM),0.3e-6,1e-18);
    EXPECT_EQ(gplkNoiseUncertainty(*p,o[0],GPLK_NOISE_TOTAL),0);
    EXPECT_NEAR(gplkNoiseUncertainty(*p,o[0],GPLK_NOISE_CLEAN),2e-6,1e-18);
    o[0].deleted=1;
    EXPECT_FALSE(gplkNoiseAvailable(*p,GPLK_NOISE_TOTAL));
    EXPECT_NEAR(static_cast<double>(o[0].residual),4e-6,1e-18);
}

TEST(testGplkGiza, irregularWeightedSpectrum)
{
    std::vector<GplkSpectrumSample> data;
    const double frequency=0.037;
    for (int i=0; i<100; ++i) {
        double t=i*3.2+0.8*std::sin(i*0.73);
        data.push_back(GplkSpectrumSample(t,5+2*std::sin(2*M_PI*frequency*t)+
                                         0.3*std::cos(2*M_PI*frequency*t),0.5+(i%7)*0.1));
    }
    // The large-error outlier should have negligible influence.
    data.push_back(GplkSpectrumSample(120.1,1000,1e6));
    GplkSpectrum result;
    std::string error;
    ASSERT_TRUE(gplkComputeSpectrum(data,0.01,0.1,result,error)) << error;
    EXPECT_NEAR(result.frequency[result.peak],frequency,0.0004);
    EXPECT_GT(result.power[result.peak],0.98);
    // Independent NumPy weighted least-squares reference (intercept + sine + cosine).
    EXPECT_NEAR(result.power[0],0.007393132645637457,1e-12);
    EXPECT_NEAR(result.power[50],0.0012407580095477044,1e-12);
    EXPECT_NEAR(result.power[130],0.0006657530375474563,1e-12);
    EXPECT_NEAR(result.power[255],0.00016638590606610215,1e-12);
    for (unsigned int i=0; i<result.power.size(); ++i) {
        EXPECT_GE(result.power[i],0); EXPECT_LE(result.power[i],1);
        EXPECT_GE(result.window[i],0); EXPECT_LE(result.window[i],1+1e-12);
    }
    const std::vector<double> powers=result.power;
    for (unsigned int i=0; i<data.size(); ++i) {
        data[i].day+=50000; data[i].value+=100; data[i].sigma*=20;
    }
    ASSERT_TRUE(gplkComputeSpectrum(data,0.01,0.1,result,error));
    for (unsigned int i=0; i<powers.size(); ++i) EXPECT_NEAR(powers[i],result.power[i],1e-10);
    EXPECT_FALSE(gplkComputeSpectrum(data,0.1,0.01,result,error));
    for (unsigned int i=0; i<data.size(); ++i) data[i].value=1;
    EXPECT_FALSE(gplkComputeSpectrum(data,0.01,0.1,result,error));
    for (unsigned int i=0; i<data.size(); ++i) data[i].day=1;
    EXPECT_FALSE(gplkComputeSpectrum(data,0.01,0.1,result,error));
}

TEST(testGplkGiza, spectrumZoomPreservesSamples)
{
    GplkSpectrum s;
    s.frequency.push_back(.01); s.frequency.push_back(.1);
    s.power.push_back(.2); s.power.push_back(.8);
    const std::vector<double> original=s.power;
    GplkSpectrumView view;
    ASSERT_TRUE(view.initialize(s));
    const double lo=view.x0,hi=view.x1;
    EXPECT_TRUE(view.rectangle(hi-.1,.9,lo+.1,.1)); // reverse drag
    EXPECT_NEAR(view.x0,lo+.1,1e-12); EXPECT_NEAR(view.x1,hi-.1,1e-12);
    EXPECT_FALSE(view.rectangle(lo,.5,lo,.5));
    view.scale(.5); EXPECT_LT(view.x1-view.x0,hi-lo);
    view.reset(); EXPECT_EQ(view.x0,lo); EXPECT_EQ(view.x1,hi);
    EXPECT_EQ(s.power,original);
    s.psd=true; s.power[0]=1e-30; s.power[1]=1e-25;
    ASSERT_TRUE(view.initialize(s));
    EXPECT_LT(view.y0,-30); EXPECT_GT(view.y1,-25);
}

TEST(testGplkGiza, nativeSpectraAndCovarianceLeaveFitUnchanged)
{
    std::auto_ptr<pulsar> p(new pulsar());
    std::strcpy(p->name,"NativeSpectrumTest"); p->detL=7;
    const int n=48;
    std::vector<observation> observations(n);
    p->obsn=&observations[0]; p->nobs=n;
    std::vector<double> times(n);
    for (int i=0;i<n;++i) times[i]=3*i+.13*std::sin(i*.7);
    const double span=times.back()-times.front(),fundamental=1/(span*n/(n-1.0));
    for (int i=0;i<n;++i) {
        const double t=times[n-1-i]; // native input sorting must retain error/ID alignment
        observation &o=observations[i]; o.sat=52601+t; o.bat=o.sat;
        o.residual=3e-6*std::cos(2*M_PI*4*fundamental*t)-1e-6*std::sin(2*M_PI*4*fundamental*t);
        o.toaErr=.5+.1*(i%7);
    }
    const longdouble firstResidual=observations[0].residual,firstDay=observations[0].sat;
    GplkSpectrum chol,weighted; std::string error;
    ASSERT_FALSE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_CHOLESKY,"/no/such/gplk-model",0,0,chol,error));
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_CHOLESKY,"MODEL T2",0,0,chol,error)) << error;
    ASSERT_EQ(chol.frequency.size(),unsigned(n/2-1)); EXPECT_TRUE(chol.psd);
    EXPECT_NEAR(chol.frequency[3],4*fundamental,1e-13);
    // A pure cosine/sine at a native Fourier frequency has known coefficients,
    // irrespective of the heteroscedastic weights. TEMPO2's PSD units are yr^3.
    const double expected=span/365.25/2/std::pow(365.25*86400,2)*10e-12;
    EXPECT_NEAR(chol.power[3]/expected,1,1e-9);
    EXPECT_EQ(p->detL,7); EXPECT_EQ(observations[0].residual,firstResidual);
    EXPECT_EQ(observations[0].sat,firstDay);
    GplkSpectrum red;
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_CHOLESKY,
                                         "MODEL T2\nMODEL T2PowerLaw 4 1e-23 0.5",0,0,red,error));
    EXPECT_NEAR(red.power[3]/expected,1,1e-8);
    EXPECT_NE(red.power[2],chol.power[2]); // a nonzero covariance changes off-frequency weighting
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_TEMPO2,"",0,0,weighted,error)) << error;
    std::vector<double> x(n),y(n),e(n),fx(n),fy(n),re(n),im(n);
    for (int i=0;i<n;++i) {
        const observation &o=observations[n-1-i]; x[i]=double(o.sat)-52601;
        y[i]=double(o.residual); e[i]=o.toaErr*1e-6;
    }
    int bins=0;
    TKspectrum(&x[0],&y[0],&e[0],n,0,0,0,0,0,4,1,1,1,&fx[0],&fy[0],&bins,0,0,&re[0],&im[0]);
    ASSERT_EQ(weighted.power.size(),unsigned(bins));
    for (int i=0;i<bins;++i) {
        EXPECT_EQ(weighted.frequency[i],fx[i]); EXPECT_EQ(weighted.power[i],fy[i]);
    }
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_CHOLESKY,"MODEL T2",1.9*fundamental,6.1*fundamental,chol,error));
    EXPECT_EQ(chol.frequency.size(),5u);
    observations[0].deleted=1; observations[1].toaErr=0;
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_TEMPO2,"",0,0,weighted,error));
    EXPECT_EQ(weighted.samples,unsigned(n-2));
    int isSet=1,fit=1; longdouble start=52601+times[10];
    p->param[param_start].aSize=1; p->param[param_start].paramSet=&isSet;
    p->param[param_start].fitFlag=&fit; p->param[param_start].val=&start;
    ASSERT_TRUE(gplkComputeNativeSpectrum(*p,2,GPLK_SPECTRUM_TEMPO2,"",0,0,weighted,error));
    EXPECT_EQ(weighted.samples,unsigned(n-12));
}

TEST(testGplkGiza, solarGeometryAndOverlayUnits)
{
    observation o={};
    o.delayCorr=1;
    o.psrPos[0]=2; // Non-unit vectors are normalized by the geometry helper.
    o.earth_ssb[0]=1; o.observatory_earth[0]=1;
    o.sun_ssb[0]=10;
    double degrees=-1;
    ASSERT_TRUE(gplkSolarSeparation(o,degrees));
    EXPECT_NEAR(degrees,0,1e-12);
    o.sun_ssb[0]=2; o.sun_ssb[1]=8;
    ASSERT_TRUE(gplkSolarSeparation(o,degrees));
    EXPECT_NEAR(degrees,90,1e-12);
    o.sun_ssb[0]=-8; o.sun_ssb[1]=0;
    ASSERT_TRUE(gplkSolarSeparation(o,degrees));
    EXPECT_NEAR(degrees,180,1e-12);
    // Spacecraft ephemeris uses observatory_earth as its SSB position, matching
    // the STL_FBAT branch in shapiro_delay.C; do not subtract Earth twice.
    std::strcpy(o.telID,"STL_FBAT");
    o.earth_ssb[0]=100; o.sun_ssb[0]=1; o.sun_ssb[1]=8;
    ASSERT_TRUE(gplkSolarSeparation(o,degrees));
    EXPECT_NEAR(degrees,90,1e-12);
    o.psrPos[0]=0;
    EXPECT_FALSE(gplkSolarSeparation(o,degrees));
    o.psrPos[0]=1; o.delayCorr=0;
    EXPECT_FALSE(gplkSolarSeparation(o,degrees));
    EXPECT_NEAR(gplkOverlayDelay(4e-6,1e-6,-1,10),4,1e-12);
    EXPECT_NEAR(gplkOverlayDelay(4e-6,1e-3,-1,10),0.004,1e-12);
    EXPECT_NEAR(gplkOverlayDelay(4e-6,1,1,10),4e-5,1e-15);
}
