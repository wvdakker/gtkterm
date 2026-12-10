/*
* GTKTerm serial communications regression tests
*
* Changes addressed::
* 1. Device monitoring: a failed udev lookup must not invalidate an
*    already-open serial port. Linux pseudo-terminals may not be
*    registered with udev.
* 2. Modem control: lis_sig() must tolerate ENOTTY as well as EINVAL
*    when a serial interface does not support modem control signals.
* 3. Linux baud configuration: correct the inverted BOTHER validation
*    condition so successful custom baud configuration is not rejected.
*
* Purpose:
* Verify that virtual serial interfaces can be used without losing
* support for standard and non-standard baud rates, and guard against
* regressions in existing serial communications functionality.
*
* Automated coverage:
* - Standard baud rates (9600 and 115200).
* - Non-standard baud rate (123456).
* - Invalid file descriptor handling.
*
* Manual integration coverage:
* - udev startup compatibility.
* - Unsupported modem control signals.
* - Serial data reception and transmission.
* - Unexpected disconnection and manual reconnection.
* - Nonexistent serial port handling.
*
* Outstanding coverage:
* - Physical serial hardware.
* - Automatic reconnection.
* - Suspend/resume behaviour.
*
* PTYs cannot validate electrical baud timing or modem control lines.
 */

#include <glib.h>
#include <pty.h>
#include <unistd.h>
#include <termios.h>
#include "config.h"
#include "serial.h"

static void test_baud(gconstpointer data)
{
    const unsigned int requested = GPOINTER_TO_UINT(data);
    int master_fd = -1;
    int slave_fd = -1;
    unsigned int actual;

    g_assert_cmpint(openpty(&master_fd, &slave_fd, NULL, NULL, NULL), ==, 0);

    /* Exercise the production implementation in src/baud.c. */
    actual = set_port_baudrate(requested, slave_fd);

    close(slave_fd);
    close(master_fd);

    g_assert_cmpuint(actual, ==, requested);
}

static void test_baud_custom(void)
{
#if defined(HAVE_LINUX_TERMIOS_H) && !defined(HAVE_CFSETOBAUD)
    test_baud(GUINT_TO_POINTER(123456));
#else
    g_test_skip("Linux termios2 implementation is not selected");
#endif
}

static void test_baud_invalid_fd(void)
{
    g_assert_cmpuint(set_port_baudrate(9600, -1), ==, 0);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);

    g_test_add_data_func("/baud/9600", GUINT_TO_POINTER(9600), test_baud);
    g_test_add_data_func("/baud/115200", GUINT_TO_POINTER(115200), test_baud);
    g_test_add_func("/baud/custom", test_baud_custom);
    g_test_add_func("/baud/invalid-fd", test_baud_invalid_fd);

    return g_test_run();
}
