module Themes_App.WaterChoice;

import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Stack;

import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace Themes_App
{
    WaterChoice::WaterChoice(const CreateParams& params)
        :
        StackPanel{ params, Orientation::Vertical }
    {
        for (RadioButton* button : { &m_freshWater, &m_saltWater })
        {
            const Water water = button->tag<Water>();
            button->bindChoice([this, water]() {
                return m_water == water;
            }, [this, water]() {
                m_water = water;
            }, RepeatChoice::Pick);
        }
    }
}
