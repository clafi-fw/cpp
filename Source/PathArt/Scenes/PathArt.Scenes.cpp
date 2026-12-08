module ClaFi.PathArt.Scenes;

import ClaFi.PathArt.BotTalentScene;
import ClaFi.PathArt.ChaseScene;
import ClaFi.PathArt.ClockworkScene;
import ClaFi.PathArt.CometScene;
import ClaFi.PathArt.EarthScene;
import ClaFi.PathArt.GhostScene;
import ClaFi.PathArt.OrreryScene;
import ClaFi.PathArt.SoftHoursScene;
import ClaFi.PathArt.LighthouseScene;
import ClaFi.PathArt.JellyfishScene;
import ClaFi.PathArt.BalloonsScene;
import ClaFi.PathArt.HighWireScene;
import ClaFi.PathArt.Scene;
import ClaFi.Core.DomEngine_Dt;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    SceneList createScenes()
    {
        SceneList scenes;
        scenes.emplace_back(std::make_unique<ChaseScene>());
        scenes.emplace_back(std::make_unique<BotTalentScene>());
        scenes.emplace_back(std::make_unique<GhostScene>());
        scenes.emplace_back(std::make_unique<ClockworkScene>());
        scenes.emplace_back(std::make_unique<CometScene>());
        scenes.emplace_back(std::make_unique<EarthScene>());
        scenes.emplace_back(std::make_unique<OrreryScene>());
        scenes.emplace_back(std::make_unique<SoftHoursScene>());
        scenes.emplace_back(std::make_unique<LighthouseScene>());
        scenes.emplace_back(std::make_unique<JellyfishScene>());
        scenes.emplace_back(std::make_unique<BalloonsScene>());
        scenes.emplace_back(std::make_unique<HighWireScene>());
        return scenes;
    }

    // Keyless, so each scene's section stands straight in the section that holds this one.
    Dom::Dt::Section createSceneViewsSchema()
    {
        Dom::Dt::Section views{};
        views.children.push_back(std::make_unique<Dom::Dt::Section>(ChaseScene::viewSchema()));
        views.children.push_back(std::make_unique<Dom::Dt::Section>(ClockworkScene::viewSchema()));
        views.children.push_back(std::make_unique<Dom::Dt::Section>(CometScene::viewSchema()));
        views.children.push_back(std::make_unique<Dom::Dt::Section>(EarthScene::viewSchema()));
        views.children.push_back(std::make_unique<Dom::Dt::Section>(OrreryScene::viewSchema()));
        views.children.push_back(std::make_unique<Dom::Dt::Section>(HighWireScene::viewSchema()));
        return views;
    }
}
