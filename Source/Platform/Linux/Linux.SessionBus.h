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

    template<typename Handle>
    [[nodiscard]] bool drainSessionBus(DBusConnection*& connection, const int timeout, Handle handle)
    {
        if (!dbus_connection_read_write(connection, timeout))
            return false;
        while (connection)
        {
            DBusMessage* message = dbus_connection_pop_message(connection);
            if (!message)
                break;
            struct MessageRef
            {
                DBusMessage* value;
                ~MessageRef() { dbus_message_unref(value); }
            } ref{ message };
            handle(message);
        }
        return connection && dbus_connection_get_is_connected(connection);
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
