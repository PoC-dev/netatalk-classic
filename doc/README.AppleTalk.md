# AppleTalk support in the operating system

Netatalk-classic doesn't bring its own implementation of DDP, the AppleTalk
counterpart to IP. The kernel has to provide it. `atalkd` and all other
programs need it to work.

## Linux

The kernel option is `CONFIG_ATALK` ("Appletalk protocol support"). Many
distributions build it as a module named `appletalk`.

1. Check if the running kernel has it:

       grep CONFIG_ATALK /boot/config-$(uname -r)

   `m` means module, `y` means built in. If the option isn't set, build a
   kernel with it.

2. Load the module and check that it is there:

       modprobe appletalk
       lsmod | grep appletalk

   The init script of the Debian package does this at every start. Elsewhere,
   have it loaded at boot, for example on distributions with systemd:

       echo appletalk > /etc/modules-load.d/appletalk.conf

Newer kernels no longer include AppleTalk. Check before you upgrade.

## NetBSD

1. Add this line to the config file of your kernel:

       options NETATALK

2. Build and install the kernel, then reboot.

Netatalk-classic hasn't been tested on NetBSD since December 2026.

## Next step

Configure the network interface in `atalkd.conf`, see `atalkd.conf(5)` and
`atalkd(8)`. When `atalkd` is running, `nbplkup` lists the AppleTalk services
on the network.
