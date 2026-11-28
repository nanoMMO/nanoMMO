#!/usr/bin/env bash
set -euo pipefail

per_step=${1:-250}
steps=${2:-8}
# Or campus, for the bots to march to Campus Martius, which has to be open,
# and fight there: scripts/campus.sh Ember 30 first.
mode=${3:-}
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
# The bots play in Ember, so that's the world we measure, or its Campus
# Martius, whose metrics have campus="1" apart from its world's.
ember='world="Ember"'
bots=()
if [[ $mode == campus ]]; then
  ember='world="Ember",campus="1"'
  bots=(udp campus)
fi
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
# In Campus Martius: its field's mean time a tick, and its kills, the
# standards taken and the towers taken, a minute. Elsewhere, none.
field="(sum(rate(nanommo_field_duration_seconds_sum{$ember}[$window]))
  / sum(rate(nanommo_field_duration_seconds_count{$ember}[$window])) > 0) or vector(0)"
kills="(60 * sum(rate(nanommo_battle_kills_total{$ember}[$window]))) or vector(0)"
captures="(60 * sum(rate(nanommo_captures_total{$ember}[$window]))) or vector(0)"
towers="(60 * sum(rate(nanommo_towers_taken_total{$ember}[$window]))) or vector(0)"

for step in $(seq 1 "$steps"); do
  first=$(( (step - 1) * per_step + 1 ))
  docker compose --progress quiet run -d --rm --label nanommo.bench=true bots \
    login server "$per_step" "$ramp" "$first" ${bots[@]+"${bots[@]}"} > /dev/null
  sleep "$ramp"
  # Bots march to Campus Martius once they've sworn at their heralds, which
  # takes a while, so its step waits for them, two minutes at most.
  if [[ $mode == campus ]]; then
    for _ in $(seq 1 60); do
      (( $(query "sum(nanommo_players_online{$ember}) or vector(0)") >= step * per_step * 95 / 100 )) && break
      sleep 2
    done
  fi
  sleep "$hold"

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
    --argjson field "$(query "($field) * 1e6")" \
    --argjson kills "$(query "$kills")" \
    --argjson captures "$(query "$captures")" \
    --argjson towers "$(query "$towers")" \
    '{players: $players, ticks_per_second: $ticks, p50_ms: $p50,
      p99_ms: $p99, sent_mb_per_second: $sent, save_p99_ms: $save,
      monsters_us: $monsters, monsters_thinking: $thinking,
      broadcast_ms: $broadcast, delta_ms: $delta, world_bytes: $world,
      world_p99_bytes: $world_p99, client_kb_per_second: $client,
      held_percent: $held, field_us: $field, kills_per_minute: $kills,
      captures_per_minute: $captures, towers_per_minute: $towers}
     | map_values(. * 10 | round / 10)')
  jq -r '"\(.players) players: \(.ticks_per_second) ticks/s, p99 \(.p99_ms) ms, saving p99 \(.save_p99_ms) ms, \(.monsters_thinking) monsters in \(.monsters_us) µs, worlds \(.broadcast_ms) ms, delta \(.delta_ms) ms, \(.world_bytes) bytes a world, \(.client_kb_per_second) KB/s a player, \(.held_percent)% held, field \(.field_us) µs, \(.kills_per_minute) kills, \(.captures_per_minute) standards and \(.towers_per_minute) towers a minute"' \
    <<< "$result" >&2
  echo "$result"
done | jq -s .
