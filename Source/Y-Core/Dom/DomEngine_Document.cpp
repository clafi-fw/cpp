module ClaFi.Core.DomEngine_Document;

import ClaFi.Core.DomEngine;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::Dom
{
    std::wstring FileFormatBase::readStream(std::wistream& stream)
    {
        if (!stream)
            return {};
        // On Windows a single wide character can compare equal to the end-of-file marker.
        // Counted reads keep U+FFFF in the input for the format to handle.
        std::wstring text;
        wchar_t buffer[4096];
        while (const std::streamsize count = stream.rdbuf()->sgetn(buffer, std::size(buffer)))
            text.append(buffer, static_cast<std::size_t>(count));
        return text;
    }

    bool FileFormatBase::match(std::wstring_view& text, const wchar_t character)
    {
        skipWhitespace(text);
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

        ClaFi::detail::WideOutput output;
        output.stream.exceptions(std::ios::badbit | std::ios::failbit);
        writeHeader(output.stream);
        saveSectionToStream(section, output.stream);
        const std::string utf8 = toUtf8(output.text());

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
        Utf8File file;
        error = readUtf8File(path, file);
        if (error)
            return false;
        if (!file.valid())
        {
            error = std::make_error_code(std::errc::illegal_byte_sequence);
            return false;
        }
        std::wstringstream text{ normalizedLineEnds<wchar_t>(file.text) };
        readHeader(text);
        {
            auto transaction = section.startTransaction();
            loadSectionFromStream(section, text);
        }
        if (text.bad() || (text.fail() && !text.eof()))
        {
            error = std::make_error_code(std::errc::invalid_argument);
            return false;
        }
        return true;
    }
}
