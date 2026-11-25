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

        [[nodiscard]] bool usesCodeStyle(const TextStyle& style)
        {
            for (const TextStyle* base = &style; base; base = base->base)
            {
                if (base->name == TextStyles::Code)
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

        void writeText(std::wstring& html, const Text& text, std::set<std::wstring>& anchors)
        {
            text.forEachRun([&](const TextRunView& run) {
                const FontWeight* weight = run.style.stated(&TextStyle::fontWeight);
                const FontStyle* face = run.style.stated(&TextStyle::fontStyle);
                const bool bold = weight && *weight >= FontWeight::SemiBold;
                const bool italic = face && *face == FontStyle::Italic;
                const bool code = usesCodeStyle(run.style);
                const bool linked = isWebLink(run.link);
                if (!run.anchor.empty())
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
                escapeHtml(html, std::wstring_view{ text.plainText() }.substr(
                    run.range.start, run.range.length));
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
                if (!run.anchor.empty())
                {
                    html += L"</span>";
                }
            });
        }
    }

    std::string proseHtml(const Article& article, const std::wstring_view fallbackTitle)
    {
        const std::wstring_view title = article.title.empty() ? fallbackTitle : article.title;
        std::wstring html = L"<!doctype html>\n<html><head><meta charset=\"utf-8\">\n"
            L"<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n<title>";
        escapeHtml(html, title);
        html += L"</title>\n<style>body{max-width:68ch;margin:3rem auto;padding:0 1.25rem;"
            L"font:1.1rem/1.55 Georgia,serif}article{white-space:pre-wrap;overflow-wrap:anywhere}"
            L"h1,h2,h3,h4{line-height:1.2}.lead{font-size:1.2em}</style>\n"
            L"</head><body><main><article><h1>";
        escapeHtml(html, title);
        html += L"</h1>";
        std::set<std::wstring> anchors;
        if (!article.lead.empty())
        {
            html += L"<p class=\"lead\">";
            writeText(html, article.lead, anchors);
            html += L"</p>";
        }
        for (const Block& block : article.blocks)
        {
            if (const auto* paragraph = std::get_if<Paragraph>(&block))
            {
                html += L"<p>";
                writeText(html, paragraph->text, anchors);
                html += L"</p>";
            }
            else if (const auto* heading = std::get_if<Heading>(&block))
            {
                const std::wstring tag = L"h" + std::to_wstring(
                    1 + std::clamp<std::size_t>(heading->level, 1, 3));
                html += L"<" + tag;
                writeAnchor(html, heading->anchor, anchors);
                html += L">";
                writeText(html, heading->text, anchors);
                html += L"</" + tag + L">";
            }
            else
            {
                throw std::invalid_argument{ "HTML export supports paragraphs and headings." };
            }
        }
        html += L"</article></main></body></html>\n";
        return toUtf8(html);
    }
}
