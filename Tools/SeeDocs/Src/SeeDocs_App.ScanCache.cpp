module SeeDocs_App.ScanCache;

import SeeDocs_App.PascalReader;
import SeeDocs_App.Surface;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace SeeDocs_App
{
    namespace
    {
        // What opens the file, and the layout it is written in: a file stating another is none.
        constexpr std::uint32_t k_cacheSignature = 0x53434453u;
        constexpr std::uint32_t k_cacheFormatVersion = 5u;

        template<typename Value, typename Record>
        concept IsRecordOf = std::same_as<std::remove_const_t<Value>, Record>;

        template<typename Value>
        concept IsText = std::same_as<Value, std::wstring> || std::same_as<Value, std::string>;

        template<typename Value>
        concept IsOptional = requires { typename Value::value_type; }
            && std::same_as<Value, std::optional<typename Value::value_type>>;

        template<typename Value>
        concept IsVector = requires { typename Value::value_type; }
            && std::same_as<Value, std::vector<typename Value::value_type>>;

        template<typename Value>
        concept IsSet = requires { typename Value::value_type; }
            && std::same_as<Value, std::set<typename Value::value_type>>;

        // **Each record's fields, in the one order** both the writer and the reader go by.
        template<typename Archive, IsRecordOf<Place> Value>
        void archiveFields(Archive& archive, Value& place)
        {
            archive(place.file, place.line);
        }

        template<typename Archive, IsRecordOf<Reference> Value>
        void archiveFields(Archive& archive, Value& reference)
        {
            archive(reference.note, reference.anchor);
        }

        template<typename Archive, IsRecordOf<HintRules> Value>
        void archiveFields(Archive& archive, Value& rules)
        {
            archive(rules.format, rules.seeLinks);
        }

        template<typename Archive, IsRecordOf<Comment> Value>
        void archiveFields(Archive& archive, Value& comment)
        {
            archive(comment.above, comment.trailing, comment.aboveLine, comment.aboveWidth,
                comment.lineWidth, comment.text, comment.reference, comment.readAt,
                comment.borrowed);
        }

        template<typename Archive, IsRecordOf<Property> Value>
        void archiveFields(Archive& archive, Value& property)
        {
            archive(property.name, property.type, property.accepts, property.defaultValue,
                property.setter, property.target, property.form, property.valueKind,
                property.optional, property.access, property.place, property.comment);
        }

        template<typename Archive, IsRecordOf<Restatement> Value>
        void archiveFields(Archive& archive, Value& restatement)
        {
            archive(restatement.type, restatement.value, restatement.fixed, restatement.place);
        }

        template<typename Archive, IsRecordOf<Event> Value>
        void archiveFields(Archive& archive, Value& event)
        {
            archive(event.type, event.alias, event.method, event.access, event.place,
                event.comment);
        }

        template<typename Archive, IsRecordOf<Field> Value>
        void archiveFields(Archive& archive, Value& field)
        {
            archive(field.name, field.type, field.value, field.isStatic, field.isConstant,
                field.access, field.place, field.comment);
        }

        template<typename Archive, IsRecordOf<Using> Value>
        void archiveFields(Archive& archive, Value& declaration)
        {
            archive(declaration.base, declaration.name, declaration.access, declaration.place,
                declaration.comment);
        }

        template<typename Archive, IsRecordOf<Function> Value>
        void archiveFields(Archive& archive, Value& function)
        {
            archive(function.name, function.kind, function.signature, function.returnType,
                function.templateParameters, function.overloadKey, function.isStatic,
                function.isVirtual, function.isDeleted, function.hasBody, function.access,
                function.place, function.comment);
        }

        template<typename Archive, IsRecordOf<EnumMember> Value>
        void archiveFields(Archive& archive, Value& member)
        {
            archive(member.name, member.value, member.place, member.comment);
        }

        template<typename Archive, IsRecordOf<Type> Value>
        void archiveFields(Archive& archive, Value& type)
        {
            archive(type.name, type.nameSpace, type.qualifiedName, type.kind, type.module,
                type.templateParameters, type.bases, type.target, type.scoped, type.exported,
                type.access, type.isControl, type.folder, type.properties, type.events,
                type.functions, type.usings, type.fields, type.members, type.restatements,
                type.place, type.comment);
        }

        template<typename Archive, IsRecordOf<FreeFunction> Value>
        void archiveFields(Archive& archive, Value& free)
        {
            archive(free.function, free.nameSpace, free.module, free.exported);
        }

        template<typename Archive, IsRecordOf<Variable> Value>
        void archiveFields(Archive& archive, Value& variable)
        {
            archive(variable.field, variable.nameSpace, variable.module, variable.declaration,
                variable.exported);
        }

        template<typename Archive, IsRecordOf<Import> Value>
        void archiveFields(Archive& archive, Value& imported)
        {
            archive(imported.name, imported.exported);
        }

        template<typename Archive, IsRecordOf<Module> Value>
        void archiveFields(Archive& archive, Value& module)
        {
            archive(module.name, module.file, module.isInterface, module.isHeader,
                module.language, module.imports);
        }

        template<typename Archive, IsRecordOf<Binding> Value>
        void archiveFields(Archive& archive, Value& binding)
        {
            archive(binding.name, binding.place);
        }

        template<typename Archive, IsRecordOf<Problem> Value>
        void archiveFields(Archive& archive, Value& problem)
        {
            archive(problem.error, problem.place, problem.text);
        }

        template<typename Archive, IsRecordOf<Republication> Value>
        void archiveFields(Archive& archive, Value& republication)
        {
            archive(republication.file, republication.nameSpace, republication.named);
        }

        template<typename Archive, IsRecordOf<EnclosedInclude> Value>
        void archiveFields(Archive& archive, Value& include)
        {
            archive(include.file, include.included, include.nameSpace);
        }

        template<typename Archive, IsRecordOf<FileRecords> Value>
        void archiveFields(Archive& archive, Value& records)
        {
            archive(records.modules, records.types, records.functions, records.variables,
                records.bindings, records.propsReads, records.problems, records.republications,
                records.enclosedIncludes);
        }

        template<typename Archive, IsRecordOf<FileStamp> Value>
        void archiveFields(Archive& archive, Value& stamp)
        {
            archive(stamp.size, stamp.written);
        }

        template<typename Archive, IsRecordOf<MacroDefinition> Value>
        void archiveFields(Archive& archive, Value& macro)
        {
            archive(macro.name, macro.body, macro.takesArguments);
        }

        template<typename Archive, IsRecordOf<FileMacros> Value>
        void archiveFields(Archive& archive, Value& macros)
        {
            archive(macros.read, macros.unread);
        }

        template<typename Archive, IsRecordOf<OwnerLookup> Value>
        void archiveFields(Archive& archive, Value& lookup)
        {
            archive(lookup.spelled, lookup.scope, lookup.found, lookup.name, lookup.bases);
        }

        template<typename Archive, IsRecordOf<AddedMembers> Value>
        void archiveFields(Archive& archive, Value& added)
        {
            archive(added.owner, added.properties, added.events, added.restatements);
        }

        template<typename Archive, IsRecordOf<CachedFile> Value>
        void archiveFields(Archive& archive, Value& file)
        {
            archive(file.path, file.stamp, file.records, file.lookups, file.added, file.macros,
                file.definesSymbols);
        }

        // Lays values out as they stand in memory - only the build that wrote the file reads it.
        class ScanCacheWriter
        {
        public:
            template<typename... Values>
            void operator()(const Values&... values)
            {
                (writeValue(values), ...);
            }
            [[nodiscard]] const std::string& bytes() const { return m_bytes; }
        private:
            template<typename Value>
            void writeValue(const Value&);
            void writeBytes(const void* data, std::size_t size);
        private:
            std::string m_bytes;
        };

        // Takes the values back in the writer's order; a file that runs short fails the read.
        class ScanCacheReader
        {
        public:
            explicit ScanCacheReader(std::string_view bytes);
            template<typename... Values>
            void operator()(Values&... values)
            {
                (readValue(values), ...);
            }
            [[nodiscard]] bool failed() const { return m_failed; }
            [[nodiscard]] bool atEnd() const { return m_byteOffset == m_bytes.size(); }
        private:
            template<typename Value>
            void readValue(Value&);
            void readBytes(void* data, std::size_t size);
            // A count of items each at least the size given that the bytes left can hold.
            [[nodiscard]] std::size_t readCheckedCount(std::size_t itemSize);
        private:
            std::string_view m_bytes;
            std::size_t m_byteOffset{ 0 };
            bool m_failed{ false };
        };

        template<typename Value>
        void ScanCacheWriter::writeValue(const Value& value)
        {
            if constexpr (std::is_arithmetic_v<Value> || std::is_enum_v<Value>)
            {
                writeBytes(&value, sizeof(Value));
            }
            else if constexpr (IsText<Value>)
            {
                writeValue(value.size());
                writeBytes(value.data(), value.size() * sizeof(typename Value::value_type));
            }
            else if constexpr (std::same_as<Value, std::filesystem::path>)
            {
                writeValue(value.native());
            }
            else if constexpr (IsOptional<Value>)
            {
                writeValue(value.has_value());
                if (value)
                    writeValue(*value);
            }
            else if constexpr (IsVector<Value> || IsSet<Value>)
            {
                writeValue(value.size());
                for (const auto& item : value)
                    writeValue(item);
            }
            else
            {
                archiveFields(*this, value);
            }
        }

        void ScanCacheWriter::writeBytes(const void* data, const std::size_t size)
        {
            m_bytes.append(static_cast<const char*>(data), size);
        }

        ScanCacheReader::ScanCacheReader(const std::string_view bytes)
            :
            m_bytes{ bytes }
        {
        }

        template<typename Value>
        void ScanCacheReader::readValue(Value& value)
        {
            if (m_failed)
                return;
            if constexpr (std::is_arithmetic_v<Value> || std::is_enum_v<Value>)
            {
                readBytes(&value, sizeof(Value));
            }
            else if constexpr (IsText<Value>)
            {
                using Unit = typename Value::value_type;
                const std::size_t size = readCheckedCount(sizeof(Unit));
                value.resize(size);
                readBytes(value.data(), size * sizeof(Unit));
            }
            else if constexpr (std::same_as<Value, std::filesystem::path>)
            {
                std::filesystem::path::string_type native;
                readValue(native);
                value = std::filesystem::path{ std::move(native) };
            }
            else if constexpr (IsOptional<Value>)
            {
                bool present = false;
                readValue(present);
                value.reset();
                if (!present)
                    return;
                typename Value::value_type item{};
                readValue(item);
                value = std::move(item);
            }
            else if constexpr (IsVector<Value>)
            {
                const std::size_t count = readCheckedCount(1);
                value.clear();
                value.reserve(count);
                for (std::size_t i = 0; i != count && !m_failed; ++i)
                    readValue(value.emplace_back());
            }
            else if constexpr (IsSet<Value>)
            {
                const std::size_t count = readCheckedCount(1);
                value.clear();
                for (std::size_t i = 0; i != count && !m_failed; ++i)
                {
                    typename Value::value_type item{};
                    readValue(item);
                    value.insert(std::move(item));
                }
            }
            else
            {
                archiveFields(*this, value);
            }
        }

        void ScanCacheReader::readBytes(void* data, const std::size_t size)
        {
            if (m_failed || size > m_bytes.size() - m_byteOffset)
            {
                m_failed = true;
                return;
            }
            std::memcpy(data, m_bytes.data() + m_byteOffset, size);
            m_byteOffset += size;
        }

        std::size_t ScanCacheReader::readCheckedCount(const std::size_t itemSize)
        {
            std::size_t count = 0;
            readBytes(&count, sizeof(count));
            if (m_failed || count > (m_bytes.size() - m_byteOffset) / itemSize)
            {
                m_failed = true;
                return 0;
            }
            return count;
        }
    }

    // **The build is read first**, so that a file another build wrote is put aside unread.
    ScanCache readScanCache(const std::filesystem::path& path, const std::wstring_view build)
    {
        std::string bytes;
        if (ClaFi::readFileBytes(path, bytes))
            return {};

        ScanCacheReader reader{ bytes };
        std::uint32_t signature = 0;
        std::uint32_t version = 0;
        ScanCache cache;
        reader(signature, version, cache.build);
        if (reader.failed() || signature != k_cacheSignature || version != k_cacheFormatVersion
            || cache.build != build)
        {
            return {};
        }
        reader(cache.mode, cache.hints, cache.symbols, cache.files);
        if (reader.failed() || !reader.atEnd())
            return {};
        return cache;
    }

    bool writeScanCache(const ScanCache& cache, const std::filesystem::path& path)
    {
        ScanCacheWriter writer;
        writer(k_cacheSignature, k_cacheFormatVersion, cache.build, cache.mode, cache.hints,
            cache.symbols, cache.files);
        return !ClaFi::writeFileBytes(path, writer.bytes());
    }
}
