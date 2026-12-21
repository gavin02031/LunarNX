#pragma once
#include <borealis.hpp>
#include "immersion.h"
#include <memory>
#include <functional>

namespace lunar::ui {
class IntroActivity final : public brls::Activity {
    std::function<void()> proceed;
    class Orbit final : public brls::Box {
        using Clock = std::chrono::steady_clock;
        Clock::time_point start = Clock::now();
    public:
        std::function<void()> finish;
        Orbit() : Box(brls::Axis::COLUMN) {}
        void draw(NVGcontext* vg,float x,float y,float w,float h,brls::Style,brls::FrameContext*) override {
            float t = std::chrono::duration<float>(Clock::now()-start).count();
            if (t>=1.55f) finish();
            auto ease=[](float f){ f=std::clamp(f,0.f,1.f); return f*f*(3-2*f); };
            float p=ease(t/.85f);
            nvgSave(vg);
            nvgTranslate(vg,x+w*.5f,y+h*.44f);
            nvgBeginPath(vg); nvgRect(vg,-w,-h,w*2,h*2);
            nvgFillPaint(vg,nvgRadialGradient(vg,0,0,0,h*.59f,nvgRGB(13,51,37),nvgRGB(4,7,10)));
            nvgFill(vg);
            nvgGlobalAlpha(vg,ease(t/.24f));
            float r=h*(.10f+.05f*p);
            nvgLineCap(vg,NVG_ROUND);
            for (int front=0;front<2;++front) {
                if (front) {
                    nvgBeginPath(vg); nvgCircle(vg,0,0,r*.73f);
                    nvgFillPaint(vg,nvgRadialGradient(vg,-r*.29f,-r*.34f,0,r,nvgRGB(50,144,103),nvgRGB(4,12,14)));
                    nvgFill(vg);
                }
                for (int k=0;k<2;++k) {
                    nvgSave(vg);
                    nvgRotate(vg,(k ? .855f : -.733f)+(k ? -1 : 1)*(1-p));
                    nvgBeginPath(vg);
                    for (int i=0;i<=64;++i) {
                        float a=3.141593f*(i*p/64+(front?0:1));
                        float u=r*std::cos(a),v=r*.38f*std::sin(a);
                        if(i) nvgLineTo(vg,u,v); else nvgMoveTo(vg,u,v);
                    }
                    nvgStrokeWidth(vg,r*.088f);
                    nvgStrokeColor(vg,k ? nvgRGB(113,255,180) : nvgRGB(26,211,126));
                    nvgStroke(vg); nvgRestore(vg);
                }
            }
            nvgGlobalAlpha(vg,ease((t-.42f)/.42f));
            nvgFontFace(vg,"sans-bold"); nvgFontSize(vg,h*.066f);
            nvgTextAlign(vg,NVG_ALIGN_CENTER|NVG_ALIGN_MIDDLE);
            nvgFillColor(vg,nvgRGB(245,255,248)); nvgText(vg,0,h*.20f,"Xphere",nullptr);
            nvgRestore(vg);
        }
    };
public:
    explicit IntroActivity(std::function<void()> next):proceed(std::move(next)) {}
    brls::View* createContentView() override {
        auto* view=new Orbit();
        auto once=std::make_shared<bool>(false);
        auto finish=[once,next=proceed] {
            if (*once) return;
            *once=true;
            brls::sync([next] {
                menuAudio().stop();
                brls::Application::popActivity(brls::TransitionAnimation::NONE,next);
            });
        };
        view->finish=finish;
        view->setFocusable(true);
        view->setHideHighlightBackground(true);
        view->registerClickAction([finish](brls::View*){finish();return true;});
        view->registerAction("",brls::ControllerButton::BUTTON_B,[finish](brls::View*){finish();return true;});
        menuAudio().play(Cue::Start);
        return view;
    }
};
}
