module SeeDocs_App.Articles;

import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App::Articles
{
    using namespace ClaFi;

    namespace
    {
        void escapeHtml(std::wstring& html, const std::wstring_view words)
        {
            for (const wchar_t character : words)
            {
                switch (character)
                {
                    case L'&':
                        html += L"&amp;";
                        break;
                    case L'<':
                        html += L"&lt;";
                        break;
                    case L'>':
                        html += L"&gt;";
                        break;
                    case L'"':
                        html += L"&quot;";
                        break;
                    default:
                        html += character;
                        break;
                }
            }
        }

        [[nodiscard]] bool isWebLink(const std::wstring_view link)
        {
            return link.starts_with(L"#") || link.starts_with(L"https://")
                || link.starts_with(L"http://") || link.starts_with(L"mailto:");
        }

        [[nodiscard]] bool usesStyle(const TextStyle& style, const std::wstring_view name)
        {
            for (const TextStyle* base = &style; base; base = base->base)
            {
                if (base->name == name)
                {
                    return true;
                }
            }
            return false;
        }

        void writeAnchor(std::wstring& html, const std::wstring_view anchor,
            std::set<std::wstring>& anchors)
        {
            if (!anchor.empty() && anchors.emplace(anchor).second)
            {
                html += L" id=\"";
                escapeHtml(html, anchor);
                html += L"\"";
            }
        }

        [[nodiscard]] std::wstring_view tagOf(const TextStyle& style)
        {
            for (const TextStyle* base = &style; base; base = base->base)
            {
                if (base->name == TextStyles::SubTitle)
                    return L"p";
                if (base->name == TextStyles::Title)
                    return L"h1";
                if (base->name == TextStyles::Heading)
                    return L"h2";
                if (base->name == TextStyles::SubHeading)
                    return L"h3";
                if (base->name == TextStyles::Section)
                    return L"h4";
            }
            return L"p";
        }

        void writeRun(std::wstring& html, const TextRunView& run, const std::wstring_view words,
            std::set<std::wstring>& anchors)
        {
            const FontWeight* weight = run.style.stated(&TextStyle::fontWeight);
            const FontStyle* face = run.style.stated(&TextStyle::fontStyle);
            const bool bold = weight && *weight >= FontWeight::SemiBold;
            const bool italic = face && *face == FontStyle::Italic;
            const bool code = usesStyle(run.style, TextStyles::Code);
            const bool linked = isWebLink(run.link);
            const bool anchored = !run.anchor.empty() && !anchors.contains(std::wstring{ run.anchor });
            if (anchored)
            {
                html += L"<span";
                writeAnchor(html, run.anchor, anchors);
                html += L">";
            }
            if (linked)
            {
                html += L"<a href=\"";
                escapeHtml(html, run.link);
                html += L"\">";
            }
            if (code)
            {
                html += L"<code>";
            }
            if (bold)
            {
                html += L"<strong>";
            }
            if (italic)
            {
                html += L"<em>";
            }
            escapeHtml(html, words);
            if (italic)
            {
                html += L"</em>";
            }
            if (bold)
            {
                html += L"</strong>";
            }
            if (code)
            {
                html += L"</code>";
            }
            if (linked)
            {
                html += L"</a>";
            }
            if (anchored)
            {
                html += L"</span>";
            }
        }
    }

    std::string proseHtml(const Text& article, const std::wstring_view fallbackTitle)
    {
        const std::wstring_view plain = article.plainText();
        std::wstring_view title = fallbackTitle;
        std::wstring body;
        std::wstring_view tag;
        std::set<std::wstring> anchors;
        article.forEachRun([&](const TextRunView& run) {
            std::wstring_view words = run.range.viewOf(plain);
            while (!words.empty())
            {
                const bool startsLine = tag.empty();
                if (startsLine)
                {
                    tag = tagOf(run.style);
                    if (body.empty() && tag == L"h1")
                    {
                        std::wstring_view heading = plain;
                        title = takeLine(heading, LineBreaks::LfOnly).text;
                    }
                    body += L"<";
                    body += tag;
                    if (tag == L"p" && usesStyle(run.style, TextStyles::SubTitle))
                        body += L" class=\"lead\"";
                    if (tag != L"p")
                        writeAnchor(body, run.anchor, anchors);
                    body += L">";
                }
                const auto line = takeLine(words, LineBreaks::LfOnly);
                if (!line.text.empty())
                    writeRun(body, run, line.text, anchors);
                if (line.separator.empty())
                    break;
                if (startsLine && line.text.empty())
                    body += L"<br>";
                body += L"</";
                body += tag;
                body += L">";
                tag = {};
            }
        });
        if (!tag.empty())
        {
            body += L"</";
            body += tag;
            body += L">";
        }
        if (plain.ends_with(k_endLine))
            body += L"<p><br></p>";
        std::wstring html = L"<!doctype html>\n<html><head><meta charset=\"utf-8\">\n"
            L"<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>";
        escapeHtml(html, title);
        html += L"</title>\n<style>body{max-width:68ch;margin:3rem auto;padding:0 1.25rem;"
            L"font:1.1rem/1.55 Georgia,serif}article{white-space:pre-wrap;overflow-wrap:anywhere}"
            L"h1,h2,h3,h4{line-height:1.2}.lead{font-size:1.2em}</style>\n</head><body><main><article>";
        html += body;
        html += L"</article></main></body></html>\n";
        return toUtf8(html);
    }
}
