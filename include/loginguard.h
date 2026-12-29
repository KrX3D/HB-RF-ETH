
#pragma once

#include <stdint.h>

// Slows down password guessing. Failures are counted per client address, so that a
// guessing client cannot lock out everybody else. Has no ESP-IDF dependencies, so
// that it can be tested on the host (test/host/test_loginguard.cpp).
//
// The first failures are free, after that every failure doubles the wait time. A
// client is forgotten some time after its last failure or when it logs in.
class LoginGuard
{
public:
    static const int MAX_CLIENTS = 8;
    static const int FREE_FAILURES = 2;
    static const int64_t FIRST_WAIT_MS = 5 * 1000;
    static const int64_t MAX_WAIT_MS = 5 * 60 * 1000;
    static const int64_t FORGET_MS = 15 * 60 * 1000;

    // Seconds until the client may try again (rounded up), 0 if it may try now.
    int secondsToWait(uint32_t address, int64_t nowMs) const
    {
        const Client *client = find(address, nowMs);
        if (client)
            return toSeconds(client->lastFailure + waitTime(client->failures) - nowMs);

        // All places are taken: wait for one instead of dropping a client. Otherwise
        // guessing from more addresses than places would reset the counters.
        int64_t shortest = FORGET_MS;
        for (const Client &c : _clients)
        {
            if (isFree(c, nowMs))
                return 0;
            int64_t left = c.lastFailure + FORGET_MS - nowMs;
            if (left < shortest)
                shortest = left;
        }
        return toSeconds(shortest);
    }

    // Only call these if secondsToWait() returned 0
    void loginFailed(uint32_t address, int64_t nowMs)
    {
        Client *client = find(address, nowMs);
        for (int i = 0; client == nullptr && i < MAX_CLIENTS; i++)
        {
            if (isFree(_clients[i], nowMs))
            {
                client = &_clients[i];
                client->address = address;
                client->failures = 0;
            }
        }
        if (client == nullptr)
            return;

        client->failures++;
        client->lastFailure = nowMs;
    }

    void loginSucceeded(uint32_t address, int64_t nowMs)
    {
        Client *client = find(address, nowMs);
        if (client)
            client->failures = 0;
    }

private:
    struct Client
    {
        uint32_t address;
        uint32_t failures; // 0: unused
        int64_t lastFailure;
    };

    Client _clients[MAX_CLIENTS] = {};

    static bool isFree(const Client &client, int64_t nowMs)
    {
        return client.failures == 0 || nowMs - client.lastFailure >= FORGET_MS;
    }

    const Client *find(uint32_t address, int64_t nowMs) const
    {
        for (const Client &c : _clients)
        {
            if (!isFree(c, nowMs) && c.address == address)
                return &c;
        }
        return nullptr;
    }

    Client *find(uint32_t address, int64_t nowMs)
    {
        return const_cast<Client *>(static_cast<const LoginGuard *>(this)->find(address, nowMs));
    }

    static int64_t waitTime(uint32_t failures)
    {
        if (failures <= (uint32_t)FREE_FAILURES)
            return 0;
        int64_t wait = FIRST_WAIT_MS;
        for (uint32_t i = FREE_FAILURES + 1; i < failures && wait < MAX_WAIT_MS; i++)
            wait *= 2;
        return wait < MAX_WAIT_MS ? wait : (int64_t)MAX_WAIT_MS;
    }

    static int toSeconds(int64_t ms)
    {
        return ms > 0 ? (int)((ms + 999) / 1000) : 0;
    }
};
