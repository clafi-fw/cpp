module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.ColorEditDialog;

import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.ColorTextFormat;
import ClaFi.Controls.Label;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Base.PanelBase;

import ClaFi.Core.Foundation;

import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::Controls
{
    export class ColorEditDialog;
    export class ColorEditor;

    // The editor's selected text format changed.
    export struct ColorTextFormatChangeEvent : public EventOf<ColorEditor>
    {
        using EventOf<ColorEditor>::EventOf;
    };

    // The color moved under one of the sliders. See Controls
    export struct ColorEditEvent : public EventOf<ColorEditDialog>
    {
        using EventOf<ColorEditDialog>::EventOf;
    };

    export void copyColor(Control& owner, Color, ColorTextFormat, InputStamp);

    // An embedded color preview with sliders and a Copy button. See Controls
    export class ColorEditor : public Panel
    {
    public:
        ColorEditor(const CreateParams&, std::wstring_view title, ColorTextFormat,
            ColorEditDialog* dialog = nullptr);
    public:
        // Raised when the editor switches the format used for copied text.
        DECLARE_EVENT(ColorTextFormatChangeEvent, OnColorTextFormatChange, onColorTextFormatChange)
    public:
        void setColor(Color);
        void setColor(const Hsl&);
        [[nodiscard]] Color color() const { return m_editedColor; }
        [[nodiscard]] Color originalColor() const { return m_originalColor; }
        [[nodiscard]] bool hasColorEdits() const;
        [[nodiscard]] ColorTextFormat colorTextFormat() const { return m_colorTextFormat; }
        void setColorTextFormat(ColorTextFormat);
    private:
        class Preview : public Panel
        {
        public:
            template<typename... Args>
            explicit Preview(const CreateParams&, const Color& shown, Args&&...);
        protected:
            void paintSurface(PaintEvent&) override;
        private:
            const Color& m_shown;
        };
        class OpacitySlider;
        template<typename TSlider>
        struct SliderRow
        {
            TSlider& slider;
            LabelWithTextLayout& valueLabel;
            void updateValueLabel() const;
        };
    private:
        template<typename TSlider, typename... Args>
        [[nodiscard]] SliderRow<TSlider> addSliderRow(std::wstring_view name, Args&&...);
        void addCopyBar();
        void updateFormatPickerReadout();
        void resetToColor(Color, const Hsl&);
        void applySliderValues();
        void copyCurrentColor(InputStamp);
        void updateReadouts();
    private:
        static constexpr float k_contentPadding = 12.0f;
        static constexpr float k_rowSpacing = 6.0f;
        static constexpr float k_cellSpacing = 8.0f;
        static constexpr float k_previewWidth = 300.0f;
        static constexpr float k_previewHeight = 96.0f;
        static constexpr float k_ringInset = 12.0f;
        static constexpr float k_barInset = 24.0f;
        static constexpr float k_nameWidth = 72.0f;
        static constexpr float k_valueWidth = 64.0f;
        static constexpr float k_sliderWidth = 220.0f;
    private:
        Color m_originalColor{};
        Hsl m_originalHsl{ m_originalColor };
        Hsl m_editedHsl{ m_originalHsl };
        Color m_editedColor{};
        ColorTextFormat m_colorTextFormat;
        ColorEditDialog* m_dialog;
        ScrollBox* m_scrollBox;
        StackPanel& m_contentColumn;
        Preview& m_preview;
        Label& m_originalColorLabel;
        SliderRow<ColorSlider> m_hueRow;
        SliderRow<ColorSlider> m_saturationRow;
        SliderRow<ColorSlider> m_lightnessRow;
        SliderRow<OpacitySlider> m_opacityRow;
        ColorSliderGroup m_hslSliders;
        ColorTextFormatPicker* m_formatPicker{ nullptr };
    };


    // Edits a color and its opacity. See Controls
    export class ColorEditDialog : public MenuDialog
    {
        friend ColorEditor;
    public:
        ColorEditDialog(Control& owner, std::wstring_view title, Color original, ColorTextFormat);
    public:
        DECLARE_EVENT(ColorEditEvent, OnEdit, onEdit) // raised when a slider changes the color
    public:
        EventConnection onColorTextFormatChange(auto&& callback)
        {
            return m_editor.onColorTextFormatChange(std::forward<decltype(callback)>(callback));
        }
        [[nodiscard]] Color color() const { return m_editor.color(); }
        [[nodiscard]] Color originalColor() const { return m_editor.originalColor(); }
        // True if a slider differs from its initial value.
        [[nodiscard]] bool hasColorEdits() const { return m_editor.hasColorEdits(); }
        // Drops the dialog under its owner and runs it until it is closed.
        void execute();
        [[nodiscard]] std::wstring_view diagnosticText() const override
        {
            return L"ColorEditDialog";
        }
    private:
        ColorEditor& m_editor;
    };


    //-------------------------------------------------------------------------


    template<typename... Args>
    ColorEditor::Preview::Preview(const CreateParams& params, const Color& shown, Args&&... args)
        :
        Panel{ params, std::forward<Args>(args)... },
        m_shown{ shown }
    {
    }
}
