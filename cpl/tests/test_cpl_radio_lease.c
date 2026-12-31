#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include "../src/cic/cpl_radio_lease.h"

static void wait_ok(pid_t pid)
{
    int status;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static void test_child_refused(const char *lock)
{
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        assert(radio_lock_open(lock, 0) < 0);
        assert(radio_lock_open(lock, 1) < 0);
        assert(radio_lock_open_range(lock, 0, 2) < 0);
        _exit(0);
    }
    wait_ok(pid);
}

static void test_aa_owner(const char *dir, const char *lock, int slot)
{
    int ready[2], done[2], lease = -1;
    char byte;
    assert(pipe(ready) == 0 && pipe(done) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (!pid) {
        close(ready[0]); close(done[1]);
        int fd = radio_lock_open(lock, slot);
        assert(fd >= 0);
        assert(write(ready[1], "x", 1) == 1);
        assert(read(done[0], &byte, 1) == 1);
        close(fd);
        _exit(0);
    }
    close(ready[1]); close(done[0]);
    assert(read(ready[0], &byte, 1) == 1);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED && lease == -1);
    assert(write(done[1], "x", 1) == 1);
    close(done[1]); close(ready[0]);
    wait_ok(pid);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_HELD);
    cpl_radio_lease_release(&lease);
    assert(lease == -1);
}

int main(void)
{
    char root[] = "/tmp/cpl-radio-lease.XXXXXX", dir[512], lock[512];
    int lease = -1;
    assert(mkdtemp(root));
    assert(snprintf(dir, sizeof dir, "%s/radio", root) > 0);
    assert(snprintf(lock, sizeof lock, "%s/owner.lock", dir) > 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_STANDALONE);
    assert(lease == -1 && access(dir, F_OK) == -1);
    assert(mkdir(dir, 0700) == 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_HELD);
    assert(fcntl(lease, F_GETFD) & FD_CLOEXEC);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED);
    test_child_refused(lock);
    cpl_radio_lease_release(&lease);
    cpl_radio_lease_release(&lease);
    assert(lease == -1 && access(lock, F_OK) == 0);
    test_aa_owner(dir, lock, 0);
    test_aa_owner(dir, lock, 1);
    assert(chmod(dir, 0755) == 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED);
    assert(chmod(dir, 0700) == 0);
    assert(chmod(lock, 0644) == 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED);
    assert(unlink(lock) == 0);
    assert(symlink("/dev/null", lock) == 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED);
    assert(unlink(lock) == 0 && rmdir(dir) == 0);
    assert(symlink(root, dir) == 0);
    assert(cpl_radio_lease_acquire(dir, &lease) == CPL_RADIO_LEASE_REFUSED);
    assert(unlink(dir) == 0 && rmdir(root) == 0);
    puts("CarPlay radio lease: PASS");
    return 0;
}
