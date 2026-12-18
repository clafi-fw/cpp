#pragma once

#include <dbus/dbus.h>

namespace ClaFi::PlatformImplementation::Linux
{
    [[nodiscard]] inline DBusConnection* openSessionBus()
    {
        DBusError error{};
        dbus_error_init(&error);
        DBusConnection* connection = dbus_bus_get_private(DBUS_BUS_SESSION, &error);
        dbus_error_free(&error);
        if (connection)
            dbus_connection_set_exit_on_disconnect(connection, FALSE);
        return connection;
    }

    inline void closeSessionBus(DBusConnection*& connection, int& descriptor)
    {
        if (!connection)
            return;

        dbus_connection_close(connection);
        dbus_connection_unref(connection);
        connection = nullptr;
        descriptor = -1;
    }
}
