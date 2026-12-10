module;
#include "../Y-Core/System/EventBindings.h"

export module ClaFi.Controls.ColorEditDialog;

import ClaFi.Controls.ColorSlider;
import ClaFi.Controls.ColorSpelling;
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
    export struct ColorSpellingChangeEvent : public EventOf<ColorEditor>
    {
        using EventOf<ColorEditor>::EventOf;
    };

    // The color moved under one of the sliders. See Controls
    export struct ColorEditEvent : public EventOf<ColorEditDialog>
    {
        using EventOf<ColorEditDialog>::EventOf;
    };

    export void copyColor(Control& owner, Color, ColorSpelling, InputStamp);

    // The color dialog controls can also be embedded in a page.
    export class ColorEditor : public Panel
    {
    public:
        ColorEditor(const CreateParams&, std::wstring_view title, ColorSpelling,
            ColorEditDialog* dialog = nullptr);
    public:
        // Raised when the editor switches the format used for copied text.
        DECLARE_EVENT(ColorSpellingChangeEvent, OnSpellingChange, onSpellingChange)
    public:
        void setColor(Color);
        void setColor(const Hsl&);
        [[nodiscard]] Color color() const { return m_color; }
        [[nodiscard]] Color original() const { return m_original; }
        [[nodiscard]] bool edited() const;
        [[nodiscard]] ColorSpelling spelling() const { return m_spelling; }
        void setSpelling(ColorSpelling);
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
        struct Row
        {
            TSlider& slider;
            WithTextLayout<Label>& value;
            void writeValue() const;
        };
    private:
        template<typename TSlider, typename... Args>
        [[nodiscard]] Row<TSlider> addRow(std::wstring_view name, Args&&...);
        void addCopyBar();
        void writeSpelling();
        void setOriginal(Color, const Hsl&);
        void colorChanged();
        void copy(InputStamp);
        void writeValues();
    private:
        // What a bar keeps clear around its own content, and the gaps inside the middle.
        static constexpr float k_barPaddingX = 12.0f;
        static constexpr float k_barPaddingY = 8.0f;
        static constexpr float k_contentPadding = 12.0f;
        static constexpr float k_rowSpacing = 6.0f;
        static constexpr float k_cellSpacing = 8.0f;
        static constexpr float k_answerSpacing = 8.0f;
        static constexpr float k_previewWidth = 300.0f;
        static constexpr float k_previewHeight = 96.0f;
        static constexpr float k_ringInset = 12.0f;
        static constexpr float k_barInset = 24.0f;
        static constexpr float k_nameWidth = 72.0f;
        static constexpr float k_valueWidth = 64.0f;
        static constexpr float k_sliderWidth = 220.0f;
    private:
        Color m_original{};
        Hsl m_originalHsl{ m_original };
        Hsl m_editedHsl{ m_originalHsl };
        Color m_color{};
        ColorSpelling m_spelling;
        ColorEditDialog* m_dialog;
        ScrollBox* m_scrollBox;
        StackPanel& m_column;
        Preview& m_preview;
        Label& m_originalSample;
        Row<ColorSlider> m_hue;
        Row<ColorSlider> m_saturation;
        Row<ColorSlider> m_luminosity;
        Row<OpacitySlider> m_opacity;
        ColorSlidersLinker m_linker;
        ColorSpellingPicker* m_spellingPicker{ nullptr };
    };


    using ColorEditForm = Form<PanelBase>;

    // Edits a color and its opacity. See Controls
    export class ColorEditDialog : public ColorEditForm
    {
        friend ColorEditor;
    public:
        ColorEditDialog(Control& owner, std::wstring_view title, Color original, ColorSpelling);
    public:
        DECLARE_EVENT(ColorEditEvent, OnEdit, onEdit) // raised when a slider changes the color
    public:
        EventConnection onSpellingChange(auto&& callback)
        {
            return m_editor.onSpellingChange(std::forward<decltype(callback)>(callback));
        }
        [[nodiscard]] Color color() const { return m_editor.color(); }
        [[nodiscard]] Color original() const { return m_editor.original(); }
        // Whether any slider stands away from where it was given.
        [[nodiscard]] bool edited() const { return m_editor.edited(); }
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
