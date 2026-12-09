# Kachi Wars spawner agent

A small, zero-dependency Node 18+ HTTP service that runs on the Docker host
(simso-main) as the systemd service `kachiwars-spawner` (user `simso`, which
has passwordless `sudo docker`).

The lobby container (`kachiwars-online`) has no Docker socket. When a player
hosts a room, the lobby calls this agent, and the agent starts one Linux
match-host container `kachiwars-dedi-N` (N = 1..SLOTS) from the
`kachiwars-dedi` image on the `kachiwars-web_default` network. When the room
ends, the lobby asks the agent to remove it.

- Every request except `GET /healthz` must be HMAC-SHA256 signed:
  `X-KW-Timestamp` (unix seconds) and `X-KW-Signature` (hex) over
  `"<timestamp>.<METHOD>.<path with query>.<raw body>"`, for example
  `1765280000.DELETE./v1/matches/abc.` (METHOD upper-case; path exactly as
  sent on the request line, including any base path in
  `DEDICATED_WEBHOOK_URL`; empty body for GET / DELETE). Binding the method
  and path means a captured signed `GET /v1/matches` cannot be replayed as a
  `DELETE` of a match. The timestamp must be within 60 s of the agent's clock
  and the compare is timing-safe. Unsigned or wrongly signed requests get
  `401`. A reverse proxy between lobby and agent must not rewrite the path.
- Stateless: running matches are read from `docker ps` labels
  (`kachiwars.spawner=1`, `kachiwars.match-id`, `kachiwars.started-at`).
- Secrets (`KW_AUTH_SECRET`, room passwords) are only written to a per-run
  0600 `--env-file` in a fresh temp directory, which is deleted as soon as
  `docker run` returns. They never appear on a command line or in the logs.
- A reaper runs every 30 s and removes exited match hosts and those older
  than `MAX_MATCH_MINUTES` (default 90).

## API (used by the lobby)

| Method and path            | Result |
|----------------------------|--------|
| `GET /healthz`             | `200 {ok:true}` (no signature needed) |
| `POST /v1/matches`         | `201 {ok, matchId, containerName, relayHost, relayPort:7777, publicEndpoint}`; `400` invalid input; `503` all slots busy. Same `matchId` again returns the running container. |
| `DELETE /v1/matches/<id>`  | `docker rm -f` of that match host, `200 {ok:true}` even if absent |
| `GET /v1/matches`          | `200 {ok, slotsTotal, slotsFree, matches:[{matchId, containerName, startedAt}]}` |

## Files

| File | Installed to |
|------|--------------|
| `agent.mjs` | `/opt/kachiwars-spawner/agent.mjs` |
| `kachiwars-spawner.service` | `/etc/systemd/system/kachiwars-spawner.service` |
| `agent.env.example` | template for `/etc/kachiwars-spawner/agent.env` |
| `test/spawner_agent_test.mjs`, `test/fake_docker.mjs` | not installed (tests) |

## Install

Run these on simso-main from this folder. None of the commands below print a
secret to the terminal.

1. Copy the agent:

   ```bash
   sudo install -d -m 0755 -o root -g root /opt/kachiwars-spawner
   sudo install -m 0644 -o root -g root agent.mjs README.md /opt/kachiwars-spawner/
   # Portable Node 22 (the unit runs /opt/kachiwars-spawner/node/bin/node):
   v=$(curl -fsS https://nodejs.org/dist/latest-v22.x/SHASUMS256.txt | grep -oE "node-v22\.[0-9]+\.[0-9]+-linux-x64\.tar\.xz" | head -1)
   curl -fsSO https://nodejs.org/dist/latest-v22.x/$v
   curl -fsS https://nodejs.org/dist/latest-v22.x/SHASUMS256.txt | grep " $v\$" | sha256sum -c -
   sudo tar -xJf $v -C /opt/kachiwars-spawner
   sudo ln -sfn /opt/kachiwars-spawner/${v%.tar.xz} /opt/kachiwars-spawner/node
   ```

2. Find the gateway IP of the lobby network (the agent binds only to this
   address, so only containers on that bridge and the host itself can reach it):

   ```bash
   docker network inspect kachiwars-web_default \
     --format '{{range .IPAM.Config}}{{.Gateway}}{{end}}'
   ```

   If that prints nothing, use the IPv4 address of the bridge interface:
   `ip -4 addr show "br-$(docker network inspect -f '{{printf "%.12s" .Id}}' kachiwars-web_default)"`.

3. Create the env file (root-owned, 0600) from the template, then set
   `AGENT_HOST` to the gateway IP and check `DEDI_IMAGE`, `KW_ONLINE_API`
   (add the lobby's `BASE_PATH` if it uses one), `SLOTS`, etc.:

   ```bash
   sudo install -d -m 0700 -o root -g root /etc/kachiwars-spawner
   sudo install -m 0600 -o root -g root agent.env.example /etc/kachiwars-spawner/agent.env
   sudoedit /etc/kachiwars-spawner/agent.env
   ```

4. Add the two secrets to that file without printing them (for example with
   `sudoedit`, or a root shell script that reads them into variables):

   - `WEBHOOK_SECRET`: a new random value, e.g. from `openssl rand -hex 32`.
     The lobby gets the same value in step 7.
   - `KW_AUTH_SECRET`: the secret the match hosts sign match results with,
     i.e. the same value the lobby verifies them with (the lobby's match
     secret; on a lobby without a separate match secret, its `KW_AUTH_SECRET`).
     Copy it from the lobby's root-only env file with `grep`, never by hand.

   Check only the key names afterwards: `sudo cut -d= -f1 /etc/kachiwars-spawner/agent.env`.

   Both secrets must be at least 32 characters and different from each other;
   the agent refuses to start otherwise.

5. Install and start the service:

   ```bash
   sudo install -m 0644 -o root -g root kachiwars-spawner.service /etc/systemd/system/
   sudo systemctl daemon-reload
   sudo systemctl enable --now kachiwars-spawner
   sudo systemctl status kachiwars-spawner --no-pager
   journalctl -u kachiwars-spawner -n 20 --no-pager
   ```

6. Check it is up (replace the IP with the gateway from step 2), from the host
   and from inside the lobby container:

   ```bash
   curl -s http://172.18.0.1:8795/healthz          # {"ok":true}
   sudo docker exec kachiwars-online node -e \
     "fetch('http://172.18.0.1:8795/healthz').then(r=>r.text()).then(console.log)"
   ```

   If the host firewall drops traffic from containers to the host (ufw or an
   INPUT DROP policy), allow TCP 8795 in on that bridge interface only.

7. Point the lobby at the agent: set `ORCHESTRATOR_MODE` to `webhook`,
   `DEDICATED_WEBHOOK_URL` to `http://<gateway-ip>:8795` and
   `DEDICATED_BOOT_GRACE_MS` to `120000` in the lobby's environment, put
   `DEDICATED_WEBHOOK_SECRET` (the agent's `WEBHOOK_SECRET` value, copied with
   `sed`/`grep` from one root-only file to the other, never printed) in the
   lobby's root-only env file, and recreate the lobby container.

   See "Lobby env (webhook mode)" below for the other settings.

### Lobby env (webhook mode)

| Variable | Default | Recommended | Meaning |
|----------|---------|-------------|---------|
| `ORCHESTRATOR_MODE` | auto | `webhook` | Use this agent for hosted rooms. |
| `DEDICATED_WEBHOOK_URL` | - | `http://<gateway-ip>:8795` | Agent base URL. |
| `DEDICATED_WEBHOOK_SECRET` | - | same as `WEBHOOK_SECRET` | HMAC key, at least 32 characters. |
| `DEDICATED_BOOT_GRACE_MS` | `45000` | `120000` | How long a new room (and an unknown match host in the reconcile loop) may go without a heartbeat before it is pruned / stopped. A match-host container can take longer than 45 s to start, load the map and register on a busy host, so set 120000 in webhook mode (the code default is unchanged). |
| `DEDICATED_IDLE_RELEASE_MS` | `180000` (3 min) | `180000` | A hosted room that nobody has entered yet, with no players and no slot reservations for this long, is deleted and its match host stopped (signed `DELETE`), even though the match host keeps heartbeating. It covers the host still loading the game. Range 1000..7200000; values under a minute are for tests only. |
| `DEDICATED_EMPTY_CLOSE_MS` | `60000` (1 min) | `60000` | The same release for a room that has had players and is empty again (everyone left). It leaves a short window to reconnect. Range 1000..7200000. |
| `DEDICATED_WEBHOOK_TIMEOUT_MS` | `20000` | - | Per-request timeout to the agent. |
| `DEDICATED_WEBHOOK_RECONCILE_MS` | `60000` | - | How often the lobby lists the agent's matches and stops orphans. |

## Operations

- Logs: `journalctl -u kachiwars-spawner -f`. One line per start, stop and
  reap with matchId, container and slot. Secrets, room passwords and
  signatures are never logged.
- Running match hosts: `sudo docker ps --filter label=kachiwars.spawner=1`.
- Restarting the agent does not stop running matches; state is read back
  from Docker.
- Changing the env file: edit with `sudoedit`, then
  `sudo systemctl restart kachiwars-spawner`.
- A container named `kachiwars-dedi-N` that the agent did not create (for
  example a compose-managed one) blocks slot N; the agent skips it and never
  removes it.

## Rollback

```bash
# 1. Lobby: remove ORCHESTRATOR_MODE=webhook, DEDICATED_WEBHOOK_URL and
#    DEDICATED_WEBHOOK_SECRET from its env file (back to the previous mode),
#    then recreate the lobby container.

# 2. Stop and disable the agent
sudo systemctl disable --now kachiwars-spawner

# 3. Remove the match hosts it started
sudo docker ps -aq --filter label=kachiwars.spawner=1 | xargs -r sudo docker rm -f

# 4. Optional: remove the files
sudo rm -f /etc/systemd/system/kachiwars-spawner.service
sudo systemctl daemon-reload
sudo rm -rf /opt/kachiwars-spawner /etc/kachiwars-spawner
```

## Test

The test runs the agent against a fake docker CLI (no Docker needed):

```bash
node --check agent.mjs
node test/spawner_agent_test.mjs
```
