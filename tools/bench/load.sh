#!/usr/bin/env bash
set -euo pipefail

per_step=${1:-250}
steps=${2:-8}
ramp=20
hold=30

query() {
  curl -s --data-urlencode "query=$1" http://localhost:9090/api/v1/query \
    | jq '.data.result[0].value[1] | tonumber'
}

stop() {
  docker ps -q --filter label=nanommo.bench | xargs -r docker rm -f > /dev/null
}
trap stop EXIT

docker compose --progress quiet build bots

window="$((hold - 5))s"
# The bots play in Ember, so that's the world we measure.
ember='world="Ember"'
quantile="sum by (le) (rate(nanommo_tick_duration_seconds_bucket{$ember}[$window]))"
saves="sum by (le) (rate(nanommo_save_duration_seconds_bucket{$ember}[$window]))"
# The monsters' share of a tick: their mean time in one, and how many thought.
monsters="rate(nanommo_monsters_duration_seconds_sum{$ember}[$window])
  / rate(nanommo_monsters_duration_seconds_count{$ember}[$window])"
# The worlds' share: putting them together and sending them, and the part of
# that spent finding what each client has already, each a mean a tick.
broadcast="rate(nanommo_broadcast_duration_seconds_sum{$ember}[$window])
  / rate(nanommo_broadcast_duration_seconds_count{$ember}[$window])"
delta="rate(nanommo_delta_duration_seconds_sum{$ember}[$window])
  / rate(nanommo_delta_duration_seconds_count{$ember}[$window])"
# Each client's world: its mean bytes a tick and its p99, the kilobytes a
# second each player gets of them, and the share of the players and monsters
# in them that the budget held back.
worlds="sum by (le) (rate(nanommo_world_bytes_bucket{$ember}[$window]))"
world="rate(nanommo_world_bytes_sum{$ember}[$window])
  / rate(nanommo_world_bytes_count{$ember}[$window])"
client="sum(rate(nanommo_world_bytes_sum{$ember}[$window]))
  / sum(nanommo_players_online{$ember})"
held="sum(rate(nanommo_world_pieces_total{$ember,how=\"held\"}[$window]))
  / sum(rate(nanommo_world_pieces_total{$ember}[$window]))"

for step in $(seq 1 "$steps"); do
  first=$(( (step - 1) * per_step + 1 ))
  docker compose --progress quiet run -d --rm --label nanommo.bench=true bots \
    login server "$per_step" "$ramp" "$first" > /dev/null
  sleep $(( ramp + hold ))

  result=$(jq -n \
    --argjson players "$(query "sum(nanommo_players_online{$ember})")" \
    --argjson ticks "$(query "rate(nanommo_tick_duration_seconds_count{$ember}[$window])")" \
    --argjson p50 "$(query "histogram_quantile(0.5, $quantile) * 1000")" \
    --argjson p99 "$(query "histogram_quantile(0.99, $quantile) * 1000")" \
    --argjson sent "$(query "rate(nanommo_bytes_sent_total{$ember}[$window]) / 1e6")" \
    --argjson save "$(query "histogram_quantile(0.99, $saves) * 1000")" \
    --argjson monsters "$(query "($monsters) * 1e6")" \
    --argjson thinking "$(query "avg_over_time(nanommo_monsters_thinking{$ember}[$window])")" \
    --argjson broadcast "$(query "($broadcast) * 1000")" \
    --argjson delta "$(query "($delta) * 1000")" \
    --argjson world "$(query "$world")" \
    --argjson world_p99 "$(query "histogram_quantile(0.99, $worlds)")" \
    --argjson client "$(query "($client) / 1000")" \
    --argjson held "$(query "($held) * 100")" \
    '{players: $players, ticks_per_second: $ticks, p50_ms: $p50,
      p99_ms: $p99, sent_mb_per_second: $sent, save_p99_ms: $save,
      monsters_us: $monsters, monsters_thinking: $thinking,
      broadcast_ms: $broadcast, delta_ms: $delta, world_bytes: $world,
      world_p99_bytes: $world_p99, client_kb_per_second: $client,
      held_percent: $held}
     | map_values(. * 10 | round / 10)')
  jq -r '"\(.players) players: \(.ticks_per_second) ticks/s, p99 \(.p99_ms) ms, saving p99 \(.save_p99_ms) ms, \(.monsters_thinking) monsters in \(.monsters_us) µs, worlds \(.broadcast_ms) ms, delta \(.delta_ms) ms, \(.world_bytes) bytes a world, \(.client_kb_per_second) KB/s a player, \(.held_percent)% held"' \
    <<< "$result" >&2
  echo "$result"
done | jq -s .
