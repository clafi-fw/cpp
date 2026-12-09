module ClaFi.Tools.WhatsClip.PicturePage;

import ClaFi.Tools.WhatsClip.Page;

import ClaFi.StdActions;

import ClaFi.Controls.ColorEditDialog;
import ClaFi.Controls.ColorSpelling;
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
import ClaFi.Core.Context.FormContext;

import ClaFi.Core.Transfer.Clipboard;
import ClaFi.Core.Transfer.Conversion;
import ClaFi.Core.Transfer.Offer;
import ClaFi.Core.Transfer.Formats;
import ClaFi.Core.Transfer.Source;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.AppTheme_Colors;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.Core.System.Props;
import ClaFi.StdLib;

namespace ClaFi::Tools::WhatsClip
{
    using namespace ::ClaFi::Controls;

    PicturePage::PicturePage(const CreateParams& params)
        :
        PicturePageBase{
            params,
            HostProps{ ScrollBars::Both },
            BodyProps{}
        },
        // **The face opens the editor and the strip drops the spellings.** Its width is stated,
        // like the reading's, so the corner holds still whatever value it reads.
        m_colorReadout{ createCornerBar<ColorReadout>(
            MinSize{ k_readoutWidth, 0.0f },
            MaxSize{ k_readoutWidth, k_maxFloat },
            Padding{ k_readoutPaddingX, k_readoutPaddingY },
            WordWrap::No,
            TextFormat{ k_readoutStyle },
            HorizontalTextAnchor::Left,
            VerticalTextAnchor::Center,
            UiElement::Button,
            OnEvent{ [this](ClickEvent&) {
                openEditor(m_colorReadout);
            } },
            SplitButton::OnDropdown{ [this](DropdownEvent& event) {
                dropSpellings(event);
            } }
        ) },
        m_zoomReadout{ createStripBar<ZoomReadout>(
            MinSize{ k_zoomReadoutWidth, 0.0f },
            MaxSize{ k_zoomReadoutWidth, k_maxFloat },
            WordWrap::No,
            TextFormat{ k_readoutStyle },
            HorizontalTextAnchor::Right,
            VerticalTextAnchor::Center
        ) },
        m_zoomSlider{ createStripBar<Slider>(
            MinSize{ k_zoomSliderWidth, 0.0f },
            MaxSize{ k_zoomSliderWidth, k_maxFloat },
            Slider::OnChange{ [this](SliderChangeEvent& event) {
                zoomFromSlider(event.newPosition);
            } }
        ) }
    {
        setCurrentItem(body());
        m_zoomSlider.setMaxPosition(k_zoomNotches);
        m_zoomSlider.setPaintTails(true);
        // The view says when its selection and its zoom move; nothing polls it. The connections
        // need no scope: the view is this page's own and goes when it does.
        body().onPixelSelect([this](PixelSelectEvent&) {
            writePixelReadout();
            writeColorReadout();
        });
        body().onZoomChange([this](ZoomChangeEvent&) {
            writeZoomReadout();
            followZoom();
        });
        // A pixel acted on is a pixel to edit, and the editor keeps the one home it has: under the
        // readout whose digits follow it while it is open.
        body().onPixelActivate([this](PixelActivateEvent&) {
            openEditor(m_colorReadout);
        });
        body().onContextPopup([this](ContextPopupEvent& event) {
            showPixelMenu(event);
        });
        connectCopyAction();
        writePixelReadout();
        writeColorReadout();
        writeZoomReadout();
        followZoom();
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

        writeStatus(std::move(status));
    }

    void PicturePage::writePixelReadout()
    {
        Text reading{};
        if (const std::optional<IntPoint> pixel = body().selection())
            reading << std::format(L"{}, {}", pixel->x, pixel->y);

        writeReadout(std::move(reading));
    }

    void PicturePage::writeColorReadout()
    {
        m_colorReadout.text() = colorText(m_editedColor ? m_editedColor : body().selectedColor());
        m_colorReadout.invalidate();
    }

    void PicturePage::writeZoomReadout()
    {
        Text reading{};
        reading << static_cast<int>(std::round(body().zoom() * 100.0f)) << L'%';
        m_zoomReadout.text() = std::move(reading);
        m_zoomReadout.invalidate();
    }

    void PicturePage::followZoom()
    {
        m_zoomSlider.setPosition(positionOf(body().zoom()), false);
    }

    void PicturePage::zoomFromSlider(const float position)
    {
        body().setZoom(zoomOf(position));
    }

    // Every spelling of the color on the readout, the one in use marked and opened on; a line
    // picked writes the readout again in it.
    void PicturePage::dropSpellings(DropdownEvent& event)
    {
        const std::optional<Color> shown = m_editedColor ? m_editedColor : body().selectedColor();

        Menu menu{ *event.control };
        const auto addGroup = [&](std::initializer_list<ColorSpelling> spellings) {
            menu.addSeparator();
            for (const ColorSpelling spelling : spellings)
            {
                Text line{ nameOf(spelling) };
                if (shown)
                {
                    line << FlexSpace{ 12.0f } << formattedSpelling(*shown, spelling);
                }
                MenuItem& item = menu.add(
                    line,
                    WordWrap::No,
                    MenuItem::OnClick{ [this, spelling](ClickEvent&) {
                        m_spelling = spelling;
                        writeColorReadout();
                    } }
                );
                if (spelling == m_spelling)
                {
                    item.onGetState([](GetStateEvent& stateEvent) {
                        stateEvent.state.selected = true;
                    });
                    item.makeCurrentItem();
                }
            }
        };
        addGroup({ ColorSpelling::CssHex, ColorSpelling::CssHexRgba });
        addGroup({
            ColorSpelling::HexRgb, ColorSpelling::HexRgba, ColorSpelling::HexArgb,
            ColorSpelling::HexBgr, ColorSpelling::HexBgra
        });
        addGroup({ ColorSpelling::DecimalRgb, ColorSpelling::DecimalRgba });
        addGroup({
            ColorSpelling::CppRgb, ColorSpelling::CppArgb,
            ColorSpelling::DelphiTColor, ColorSpelling::DelphiTAlphaColor
        });
        menu.executeUnder(m_colorReadout);
    }

    // **What a copy takes is the color**, spelled the way the readout spells it now. The picture
    // came off the clipboard and putting it back says nothing; the digits are what a pixel is worth
    // taking away. The page claims the command rather than the view, so the key answers wherever
    // the focus rests on the page - the picture, the readout, the zoom slider.
    void PicturePage::connectCopyAction()
    {
        onGetActionState([this](GetActionStateEvent& event) {
            if (&event.action != &StdActions::copy)
                return;

            // Claimed whether or not a pixel is selected: a page that cannot copy right now is not
            // a page the command is about something else on.
            event.claim({ .enabled = body().selectedColor().has_value() });
        });

        onActionClick([this](ActionClickEvent& event) {
            if (&event.action == &StdActions::copy)
                copyColor(event.stamp);
        });
    }

    // **One format out**: the digits, which an application that has never heard of this viewer
    // reads as the text they are.
    void PicturePage::copyColor(const InputStamp stamp)
    {
        const std::optional<Color> color = body().selectedColor();
        if (!color)
            return;

        Transfer::Source source{};
        source.add<Transfer::PlainText>(spell(*color, m_spelling));
        formContext().clipboard().set(std::move(source), stamp);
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
                openEditor(*clickEvent.control);
            } }
        );
        edit.setEndIcon(EndIcon::OpensWindow);
        if (!body().selectedColor())
        {
            edit.onGetState([](GetStateEvent& stateEvent) {
                stateEvent.state.enabled = false;
            });
        }

        menu.execute();
    }

    // **The editor's color stands in the readout while it is open**, so the digits follow the
    // sliders, and the pixel's own comes back once it closes. A copy out of the editor takes
    // the clipboard, and this viewer then shows what it took - the picture goes with its tab,
    // and the editor with the picture.
    void PicturePage::openEditor(Control& owner)
    {
        const std::optional<Color> selected = body().selectedColor();
        if (!selected)
            return;

        ColorEditDialog editor{
            owner,
            L"Edit color",
            *selected,
            m_spelling
        };
        // Declared after the editor, so it is dropped before the emitter it is on.
        const ScopedEventConnection follow = editor.onEdit([this, &editor](ColorEditEvent&) {
            m_editedColor = editor.color();
            writeColorReadout();
        });
        editor.execute();

        m_editedColor.reset();
        writeColorReadout();
    }

    Text PicturePage::colorText(const std::optional<Color> color) const
    {
        Text text{};
        if (!color)
        {
            text << ColoredText{ InkGrade::Muted, L"No pixel" };
            return text;
        }

        const Color shown = *color;
        text << InTextIcon{ k_swatchSize, [shown](DrawIconEvent& event) {
            const float radius = event.iconWidth() / 2.0f;
            event.canvas().fillCircle(event.iconCenter(), radius, shown);
            event.canvas().drawCircle(event.iconCenter(), radius, event.textRgb(InkGrade::Muted),
                event.scaledStrokeWidth(Thickness::Thin));
        } };
        text << Space{ k_swatchGap };
        text << formattedSpelling(shown, m_spelling);
        return text;
    }

    Text PicturePage::formattedSpelling(const Color color, const ColorSpelling spelling)
    {
        Text value{};
        appendSpelling(value, color, spelling);
        return Text{ StyledText{ TextStyles::Code, SizedText{ k_readoutFontSize, value } } };
    }

    float PicturePage::zoomOf(const float position)
    {
        const float zoom = PictureView::k_minZoom * std::pow(PictureView::k_zoomStep, position);
        return std::clamp(zoom, PictureView::k_minZoom, PictureView::k_maxZoom);
    }

    float PicturePage::positionOf(const float zoom)
    {
        return std::log(zoom / PictureView::k_minZoom) / std::log(PictureView::k_zoomStep);
    }
}
