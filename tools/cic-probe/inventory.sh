#!/bin/sh
# Read-only inventory of known paths. No network service starts or writes.
echo '=== CIC OS ==='
uname -a
echo '=== Libraries / current AA binaries ==='
for d in /proc/boot /lib /usr/lib /mnt/hbdebug/aap; do
    for n in libc.so.2 ldqnx.so.2 libsocket.so libsocket.so.2 libsocket.so.3 libusbdi.so.2 libasound.so.2 AAPlugin.so libcicaa.so; do
        if [ -f "$d/$n" ]; then
            ls -l "$d/$n"
            cksum "$d/$n" 2>/dev/null
        fi
    done
done
echo '=== Entropy device nodes ==='
ls -l /dev/random /dev/urandom 2>/dev/null
echo '=== END ==='
