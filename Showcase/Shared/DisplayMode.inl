        struct DisplayMode
        {
            IntSize size{};
            double refreshHz{};
            bool operator==(const DisplayMode&) const = default;
        };

#ifdef _WIN32
        [[nodiscard]] HMONITOR playbackMonitor(FormBase& form)
        {
            const HWND window =
                static_cast<PlatformImplementation::Windows::FormWindow&>(form.window()).handle();
            return MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
        }

        [[nodiscard]] DisplayMode readDisplayMode(const HMONITOR monitor, std::error_code& error)
        {
            const PlatformImplementation::Windows::DisplayInfo info =
                PlatformImplementation::Windows::displayInfo(monitor, error);
            return { info.bounds.dimensions(), info.refreshHz };
        }
#else
        [[nodiscard]] DisplayMode readDisplayMode(FormBase& form)
        {
            const auto [size, hz] =
                static_cast<PlatformImplementation::Wayland::Window&>(form.window()).outputMode();
            return { size, hz };
        }
#endif
