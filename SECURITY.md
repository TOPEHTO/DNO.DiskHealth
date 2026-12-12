# Security model

The GUI never requires root. The system D-Bus reader authorizes each operation
using polkit and the caller's unique system bus name. The public operations are Discover, Read and Operate. Commands, paths and arbitrary smartctl flags cannot be
submitted by the GUI. Discovered tokens bind a Linux block device's sysfs
identity and disk sequence. Devices are revalidated before each read and operation. RAID targets are accepted
only from smartctl --scan, with allowlisted type/path shapes. MegaRAID synthetic
/dev/bus/N targets bind the controller ioctl device. RAID history includes the
reported serial; without it no history is stored. Mutating RAID operations also
require a fresh matching serial from the selected slot. This is not an atomic
hardware lock: do not hot-swap a drive while operating on it.

The service executes only /usr/bin/pkcheck and /usr/sbin/smartctl, with a fixed
environment, separate argument vectors, a 20-second read timeout and a 2 MiB
output limit. It never executes a shell. Operate accepts only short/long/abort,
SMART on/off, bounded APM/AAM values and ATA standby timer codes (except reserved
254). A separate org.dno.DiskHealth.modify polkit action requires administrator
authentication without auth_admin_keep. The GUI asks for the target and operation
confirmation. Background polling never calls Operate. There is no erase, format,
firmware update, arbitrary passthrough or shell API. SMART reads are non-destructive but
some devices and USB bridges may wake up.

Default policy rejects inactive and remote sessions; active local sessions
require administrator authentication. No setuid executable, disk group
membership, password storage, permissive device rules or NOPASSWD is needed.
The reader remains privileged because hardware ioctl access is required.

Report a suspected vulnerability privately to the distributor/maintainer of
your copy. No public contact or hosting service is claimed by this project.
Do not include unredacted disk identifiers in a public report.


0.2.1: Operate returns a revalidated diagnostic snapshot of the same target under
the authorization already granted for that operation. This creates no lasting
read grant. Later Read calls still consult polkit. pkcheck status codes are
handled according to https://distributions.freedesktop.org/software/polkit/docs/latest/pkcheck.1.html .
