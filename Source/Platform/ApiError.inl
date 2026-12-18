namespace ClaFi::PlatformImplementation
{
    namespace
    {
        template<typename Write>
        void reportFailure(const std::error_code code, const std::source_location& loc, Write write)
        {
            using Diagnostic::Options::ApiErrors;
            std::string message = std::format("ClaFi: API call failed in {} at {}:{} - {}",
                loc.function_name(), loc.file_name(), loc.line(), code.message());
            if constexpr (Diagnostic::Options::apiErrors() == ApiErrors::Throw)
                throw std::system_error(code, message);
            else
            {
                message += '\n';
                write(message.c_str());
            }
        }
    }
}
