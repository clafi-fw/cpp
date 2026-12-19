module ClaFi.PathArt.Scene;

import ClaFi.Core.Dom_StdSerializers;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    SceneParams SceneParams::FromCanvas(const Graphics::Canvas& canvas, const FloatRect& bounds)
    {
        return { bounds, canvas.transform(), canvas.backend()->type() };
    }

    void SceneWeather::readNames(const std::wstring_view effectName, const std::wstring_view lightningName)
    {
        const auto found = std::ranges::find(k_weatherEffectNames, effectName);
        if (found != k_weatherEffectNames.end())
            effect = static_cast<WeatherEffect>(found - k_weatherEffectNames.begin());
        if (lightningName == L"On" || lightningName == L"Off")
            lightning = lightningName == L"On";
    }

    namespace
    {
        constexpr std::wstring_view k_resumePlayback{ L"ResumePlayback" };
        constexpr std::wstring_view k_playbackSeconds{ L"PlaybackSeconds" };
    }

    void Scene::setPlaybackSeconds(const double seconds)
    {
        m_playbackSeconds = std::isfinite(seconds) && seconds >= 0.0
            && seconds < static_cast<double>(std::numeric_limits<std::int64_t>::max()) ? seconds : 0.0;
    }

    void Scene::drawPlayback(Graphics::Canvas& canvas, const FloatRect& bounds, const SceneTime time)
    {
        draw(canvas, bounds, time);
        if (offersPlaybackResume())
            setPlaybackSeconds((static_cast<double>(time.cyclesPassed) + time.cycleTime) * cycleDuration().count());
    }

    Dom::Dt::Section Scene::playbackSchema()
    {
        return {
            Dom::Dt::Value{ k_resumePlayback, true },
            Dom::Dt::Value{ k_playbackSeconds, 0.0 }
        };
    }

    void Scene::storePlaybackIn(Dom::Section& views) const
    {
        if (views.child(name()))
            storePlayback(views.childSection(name()));
    }

    void Scene::restorePlaybackFrom(const Dom::Section& views)
    {
        if (views.child(name()))
            restorePlayback(views.childSection(name()));
    }

    void Scene::storePlayback(Dom::Section& view) const
    {
        storeView(view);
        if (offersPlaybackResume())
        {
            (view / k_resumePlayback).set(m_resumePlayback);
            (view / k_playbackSeconds).set(m_resumePlayback ? m_playbackSeconds : 0.0);
        }
    }

    void Scene::restorePlayback(const Dom::Section& view)
    {
        restoreView(view);
        if (offersPlaybackResume())
        {
            m_resumePlayback = (view / k_resumePlayback).get<bool>();
            setPlaybackSeconds(m_resumePlayback ? (view / k_playbackSeconds).get<double>() : 0.0);
        }
    }
}
