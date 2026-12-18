module ClaFi.Core.DomEngine_Document;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom
{
    std::wstring FileFormatBase::readStream(std::wistream& stream)
    {
        std::wostringstream buffer;
        buffer << stream.rdbuf();
        return std::move(buffer).str();
    }

    void FileFormatBase::skipWs(std::wstring_view& text)
    {
        while (!text.empty() && std::iswspace(text.front()))
            text.remove_prefix(1);
    }

    bool FileFormatBase::match(std::wstring_view& text, const wchar_t character)
    {
        skipWs(text);
        if (text.empty() || text.front() != character)
            return false;
        text.remove_prefix(1);
        return true;
    }

    bool FileFormatBase::saveSectionToFile(const Section& section,
        const std::filesystem::path& path) const
    {
        try
        {
            saveSectionToFileOrThrow(section, path);
            return true;
        }
        catch (const std::ios_base::failure&)
        {
            return false;
        }
    }

    void FileFormatBase::saveSectionToFileOrThrow(const Section& section,
        const std::filesystem::path& path) const
    {
        const std::filesystem::path directory = path.parent_path();
        if (!directory.empty() && !std::filesystem::exists(directory))
            std::filesystem::create_directories(directory);

        std::wostringstream text;
        text.exceptions(std::ios::badbit | std::ios::failbit);
        writeHeader(text);
        saveSectionToStream(section, text);
        const std::string utf8 = toUtf8(text.view());

        // Text mode preserves the platform's line endings after encoding the document as UTF-8.
        writeFileBytesOrThrow(path, utf8, std::ios::out);
    }

    bool FileFormatBase::loadSectionFromFile(Section& section, const std::filesystem::path& path) const
    {
        std::error_code error;
        return loadSectionFromFile(section, path, error);
    }

    bool FileFormatBase::loadSectionFromFile(Section& section, const std::filesystem::path& path,
        std::error_code& error) const
    {
        std::string utf8;
        error = readFileBytes(path, utf8);
        if (error)
            return false;
        const std::string_view body = utf8Bytes(utf8).body;
        std::wstringstream text{ fromUtf8(normalizedLineEnds(body)) };
        readHeader(text);
        {
            auto transaction = section.startTransaction();
            loadSectionFromStream(section, text);
        }
        return true;
    }
}
