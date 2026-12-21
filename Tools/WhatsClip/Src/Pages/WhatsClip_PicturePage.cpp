module ClaFi.Tools.WhatsClip.PicturePage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.StdActions;

import ClaFi.Controls.ColorEditDialog;
import ClaFi.Controls.ColorTextFormat;
import ClaFi.Controls.Menu;
import ClaFi.Controls.PictureView;
import ClaFi.Controls.SplitButton;
import ClaFi.Controls.Slider;
import ClaFi.Controls.Label;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.SliderBase;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace ::ClaFi::Controls;

    PicturePage::PicturePage(const CreateParams& params,
        std::function<void(ColorTextFormat)> onColorTextFormatChanged)
        :
        PicturePageBase{
            params,
            HostProps{ ScrollBars::Both },
            BodyProps{}
        },
        m_onColorTextFormatChanged{ std::move(onColorTextFormatChanged) },
        // A fixed width keeps the button in place when the color format changes.
        m_colorReadout{ addCornerControl<ColorReadout>(
            FixedWidth{ k_readoutWidth },
            Padding{ k_readoutPaddingX, k_readoutPaddingY },
            WordWrap::No,
            TextFormat{ k_readoutStyle },
            HorizontalTextAnchor::Left,
            VerticalTextAnchor::Center,
            Elements::Button,
            OnEvent{ [this](ClickEvent&) {
                openColorEditor(m_colorReadout);
            } },
            makeOnEvent(this, &PicturePage::showColorFormatMenu)
        ) },
        m_zoomReadout{ addStatusControl<LabelWithTextLayout>(
            FixedWidth{ k_zoomReadoutWidth },
            WordWrap::No,
            TextFormat{ k_readoutStyle },
            HorizontalTextAnchor::Right,
            VerticalTextAnchor::Center
        ) },
        m_zoomSlider{ addStatusControl<Slider>(
            FixedWidth{ k_zoomSliderWidth },
            Slider::OnChange{ [this](SliderChangeEvent& event) {
                setZoomFromSlider(event.newPosition);
            } }
        ) }
    {
        setCurrentItem(body());
        m_zoomSlider.setMaxPosition(PictureView::maxZoomSliderPosition());
        m_zoomSlider.setMagnifierHandlesVisible(true);
        // The view says when its selection and its zoom move; nothing polls it. The connections
        // need no scope: the view is this page's own and goes when it does.
        body().onSelectionChange([this](PictureView::SelectionChangeEvent&) {
            updatePixelCoordinates();
            updateColorReadout();
        });
        body().onZoomChange([this](PictureView::ZoomChangeEvent&) {
            updateZoomReadout();
            syncZoomSlider();
        });
        // A pixel acted on is a pixel to edit, and the editor keeps the one home it has: under the
        // readout whose digits follow it while it is open.
        body().onPixelActivate([this](PictureView::PixelActivateEvent&) {
            openColorEditor(m_colorReadout);
        });
        body().connectEvent(this, &PicturePage::showPixelMenu);
        connectCopyAction();
        updatePixelCoordinates();
        updateColorReadout();
        updateZoomReadout();
        syncZoomSlider();
    }

    void PicturePage::setColorTextFormat(const ColorTextFormat colorFormat)
    {
        if (m_colorTextFormat == colorFormat)
        {
            return;
        }
        m_colorTextFormat = colorFormat;
        updateColorReadout();
        if (m_onColorTextFormatChanged)
        {
            m_onColorTextFormatChanged(colorFormat);
        }
    }

    // **What the format offers**, decoded by whoever knows how to. The standard picture format is
    // served from whichever spelling the platform ranks first and answers pixels whichever that
    // was - a PNG or a DIB out of its bytes, a GDI bitmap read off the object its handle names -
    // so there is one route here and no table of decoders. The bitmap is moved out of the answer
    // rather than copied, a screenshot being megabytes of it.
    void PicturePage::showContent(Transfer::Offer& offer, const Transfer::Format& format)
    {
        m_picture = Graphics::Bitmap{};
        Transfer::Payload payload = offer.read(format);
        if (Graphics::Bitmap* decoded = std::any_cast<Graphics::Bitmap>(&payload))
            m_picture = std::move(*decoded);

        body().setPicture(m_picture.empty() ? nullptr : &m_picture);

        Text status{};
        if (m_picture.empty())
            status << clipboardReadFailure(offer.readError());
        else
            status << std::format(L"{} \u00d7 {} pixels", m_picture.width(), m_picture.height());

        setStatusText(std::move(status));
    }

    void PicturePage::updatePixelCoordinates()
    {
        Text reading{};
        if (const std::optional<IntPoint> pixel = body().selection())
            reading << std::format(L"{}, {}", pixel->x, pixel->y);

        setReadoutText(std::move(reading));
    }

    void PicturePage::updateColorReadout()
    {
        const std::optional<Color> shown = m_previewColor ? m_previewColor : body().selectedColor();
        m_colorReadout.setDisplayText(colorReadoutText(shown, m_colorTextFormat),
            TextRefresh::Paint);
    }

    void PicturePage::updateZoomReadout()
    {
        Text reading{};
        reading << static_cast<int>(std::round(body().zoom() * 100.0f)) << L'%';
        m_zoomReadout.setDisplayText(std::move(reading), TextRefresh::Paint);
    }

    void PicturePage::syncZoomSlider()
    {
        m_zoomSlider.setPosition(PictureView::sliderPositionFromZoom(body().zoom()), false);
    }

    void PicturePage::setZoomFromSlider(const float position)
    {
        body().setZoom(PictureView::zoomFromSliderPosition(position));
    }

    void PicturePage::showColorFormatMenu(DropdownEvent& event)
    {
        const std::optional<Color> shown = m_previewColor ? m_previewColor : body().selectedColor();

        if (const std::optional<ColorTextFormat> picked = pickColorTextFormat(event.button(),
            shown, m_colorTextFormat))
        {
            setColorTextFormat(*picked);
        }
    }

    // Copy uses the selected pixel even when the zoom slider has focus.
    void PicturePage::connectCopyAction()
    {
        bindAction(*this, StdActions::copy, [this] { return body().selectedColor().has_value(); },
            [this](ActionClickEvent& event) { copySelectedColor(event.stamp); });
    }

    void PicturePage::copySelectedColor(const InputStamp stamp)
    {
        const std::optional<Color> color = body().selectedColor();
        if (!color)
            return;

        Controls::copyColor(*this, *color, m_colorTextFormat, stamp);
    }

    // **The corner's two commands, at the pixel itself.** The view has already selected the pixel
    // the press landed on - see PictureView::nestedContextPopup - so both act on what was pointed
    // at. The editor is owned by the line that opened it, which is what stands it over the menu.
    void PicturePage::showPixelMenu(ContextPopupEvent& event)
    {
        event.stopPropagation();

        Menu menu{ body() };
        menu.add(StdActions::copy);
        MenuItem& edit = menu.add(
            L"Edit color",
            MenuItem::OnClick{ [this](ClickEvent& clickEvent) {
                openColorEditor(*clickEvent.control);
            } }
        );
        edit.setEndIcon(EndIcon::OpensWindow);
        if (!body().selectedColor())
        {
            edit.bindEnabled([]() {
                return false;
            });
        }

        menu.execute();
    }

    // **The editor's color stands in the readout while it is open**, so the digits follow the
    // sliders, and the pixel's own comes back once it closes. A copy out of the editor takes
    // the clipboard, and this viewer then shows what it took - the picture goes with its tab,
    // and the editor with the picture.
    void PicturePage::openColorEditor(Control& owner)
    {
        const std::optional<Color> selected = body().selectedColor();
        if (!selected)
            return;

        ColorEditDialog editor{
            owner,
            L"Edit color",
            *selected,
            m_colorTextFormat
        };
        // Declared after the editor, so it is dropped before the emitter it is on.
        const ScopedEventConnection follow = editor.onEdit([this, &editor](ColorEditEvent&) {
            m_previewColor = editor.color();
            updateColorReadout();
        });
        editor.execute();

        m_previewColor.reset();
        updateColorReadout();
    }
}
