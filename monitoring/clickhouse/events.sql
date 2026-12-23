-- Gameplay events, inserted by the recorder from the Redis stream.
CREATE TABLE IF NOT EXISTS nanommo.events
(
    time DateTime64(3, 'UTC'),
    world LowCardinality(String),
    land LowCardinality(String),
    kind LowCardinality(String),
    -- Name of the monster, item or quest.
    what LowCardinality(String),
    player String,
    x Float32,
    z Float32,
    monster UInt32,
    item UInt32,
    count UInt32,
    quest UInt32,
    level UInt32
)
ENGINE = MergeTree
-- Monthly partitions, so the TTL can drop whole parts.
PARTITION BY toYYYYMM(time)
-- Most queries filter by kind and then by time.
ORDER BY (kind, time)
TTL toDateTime(time) + INTERVAL 1 YEAR;
