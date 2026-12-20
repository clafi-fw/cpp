export module ClaFi.Tools.WhatsClip.PicturePage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.Controls.ColorTextFormat;
import ClaFi.Controls.PictureView;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Label;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace Controls;

    // The pixel readout opens the color editor. Its dropdown selects the text format for Copy.
    using PicturePageBase = WithBody<RepresentationPage, PictureView>;
    export class PicturePage : public PicturePageBase
    {
    public:
        explicit PicturePage(const CreateParams&,
            std::function<void(ColorTextFormat)> onColorTextFormatChanged = {});
    public:
        void setColorTextFormat(ColorTextFormat colorFormat);
    protected:
        void showContent(Transfer::Offer&, const Transfer::Format&) override;
    private:
        // The button displays the selected color in the current text format.
        using ColorReadout = WithTextLayout<SplitButton>;
    private:
        void updatePixelCoordinates();
        void updateColorReadout();
        void updateZoomReadout();
        // Update the slider without sending a change back to the view.
        void syncZoomSlider();
        void setZoomFromSlider(float position);
        void showColorFormatMenu(DropdownEvent&);
        // The page volunteering as the subject of Copy, the way HexView does for its own commands.
        void connectCopyAction();
        void copySelectedColor(InputStamp stamp);
        void showPixelMenu(ContextPopupEvent&);
        // Owned by whatever raised it, so a menu's editor stands over the menu and not over the
        // corner the readout sits in.
        void openColorEditor(Control& owner);
    private:
        static constexpr float k_readoutWidth = 176.0f;
        static constexpr float k_zoomReadoutWidth = 44.0f;
        static constexpr float k_zoomSliderWidth = 250.0f;
        static constexpr float k_readoutPaddingX = 6.0f;
        static constexpr float k_readoutPaddingY = 1.0f;
    private:
        // Held here because the view borrows.
        Graphics::Bitmap m_picture{};
        ColorTextFormat m_colorTextFormat{ ColorTextFormat::HexRgb };
        std::function<void(ColorTextFormat)> m_onColorTextFormatChanged;
        // While the editor is open the readout previews its color.
        std::optional<Color> m_previewColor{};
        ColorReadout& m_colorReadout;
        LabelWithTextLayout& m_zoomReadout;
        Slider& m_zoomSlider;
    };
}
