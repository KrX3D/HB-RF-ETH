// Host unit test for include/loginguard.h
// Build and run: test/host/run.sh
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include "loginguard.h"

static const int64_t MINUTE = 60 * 1000;

int main()
{
    // two free failures, then 5 s doubling up to 5 minutes
    {
        LoginGuard guard;
        int64_t now = 1000;
        const int expected[] = {0, 0, 5, 10, 20, 40, 80, 160, 300, 300, 300};
        for (int wait : expected)
        {
            assert(guard.secondsToWait(1, now) == 0);
            guard.loginFailed(1, now);
            assert(guard.secondsToWait(1, now) == wait);
            if (wait > 0)
                assert(guard.secondsToWait(1, now + wait * 1000 - 1) == 1);
            now += wait * 1000;
        }
        // other clients are not affected
        assert(guard.secondsToWait(2, now - 1) == 0);
        assert(guard.secondsToWait(1, now - 1) == 1);

        // forgotten after a while
        now += 15 * MINUTE;
        guard.loginFailed(1, now);
        assert(guard.secondsToWait(1, now) == 0);
    }

    // a successful login resets the counter
    {
        LoginGuard guard;
        guard.loginFailed(1, 0);
        guard.loginFailed(1, 0);
        guard.loginSucceeded(1, 0);
        guard.loginFailed(1, 0);
        guard.loginFailed(1, 0);
        assert(guard.secondsToWait(1, 0) == 0);
        guard.loginFailed(1, 0);
        assert(guard.secondsToWait(1, 0) == 5);
    }

    // many addresses do not push each other out
    {
        LoginGuard guard;
        for (int i = 0; i < LoginGuard::MAX_CLIENTS; i++)
            guard.loginFailed(100 + i, i * 1000);
        int64_t now = 10 * 1000;
        assert(guard.secondsToWait(1, now) == 15 * 60 - 10);
        assert(guard.secondsToWait(100, now) == 0);
        // the oldest one makes room
        now = 15 * MINUTE;
        assert(guard.secondsToWait(1, now) == 0);
        guard.loginFailed(1, now);
        assert(guard.secondsToWait(2, now) == 1);
    }

    printf("all loginguard tests passed\n");
    return 0;
}
