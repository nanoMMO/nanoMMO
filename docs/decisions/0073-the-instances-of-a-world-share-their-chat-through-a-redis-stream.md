# 73. The instances of a world share their chat through a Redis stream

## Status

Accepted

## Context

A world is more than one process while its Campus Martius runs
([0048](0048-campus-martius-is-its-worlds-instance-with-one-land-open-on-a-schedule.md)) and during a
handover ([0016](0016-deploy-with-compose-to-one-server.md)). Until 0.118.69 the chat was sent to the
players of one process. Guild members in the Meadows and in Campus Martius didn't read each other's lines
as they were said, and a whisper to a player in the battle told the sender that the player was offline and waited
for their next login. The instances shared the last 50 lines of the world and of each guild in Redis,
which a player read at the next login.

A `/mute` held on one instance as well. That mattered little while the chat stayed on one, and with a
shared chat a muted player could talk to the whole world from Campus Martius.

## Decision

- **An instance writes what the others need to know into a Redis stream**, `chat:<world>:live`, cut to about
  a thousand entries. A line to the world or a guild goes in with its text, and a mute with its end. For a
  whisper it is the name of the character, since the text waits in the list it already had.
- **The entry goes in with the transaction that keeps the line**, which leaves a line at the one round trip
  to Redis that it took before.
- **Each instance reads the stream from the last id it saw**, on a thread with a separate connection that
  blocks in `XREAD` (`ChatFeed`, `server/net/chat_feed.h`). It posts what it read to the thread of the
  game, as the storage thread does with its answers
  ([0071](0071-mysql-and-the-logins-on-a-thread-beside-the-tick.md)), and skips the entries it wrote.
- **The lease says who is offline.** The sender of a whisper gets the notice about it when no instance has
  the lease of the character ([0031](0031-a-character-is-leased-to-one-instance-at-a-time.md)).

## Alternatives considered

- Redis Pub/Sub. It is the shortest to write, and a message reaches whoever is subscribed at that moment.
  A server that reconnects would miss what was said in between, while a stream lets it go on from the
  last id it read, through the `XREAD` that the saver already uses.
- NATS. It is made for messages between many services and would do this well, with one more server to run,
  secure and watch. It is the one to look at again when the worlds spread over several machines.
- Kafka, or Redpanda with the same protocol. They keep large logs for many readers, and would suit the
  analytics events if those outgrow Redis. For a few lines of chat a second on one machine they are too
  heavy.
- Sending from instance to instance, which Consul knows. Each pair would need a connection with a
  login and retries, to save one hop through Redis.
- The text of a whisper in the stream. The other instance would then have the text without a trip to
  Redis, and a server that stopped before it delivered the whisper would lose it.

## Consequences

- Chat between instances depends on Redis, as the saves and the leases do. Without it, the players of one
  instance still read each other.
- The stream keeps lines of guild chat in Redis for about a thousand entries, beside the lists that have
  the last 50 of each guild.
- An instance has one more thread and one more connection to Redis, and stopping it takes up to half a
  second longer.
- Movement, fights and the units in view stay in the memory of one process, where a broker would add delay
  to a tick of 50 ms.
- Another message between instances, such as a kick from the other side of a world, is a new kind of entry
  and a case in `ChatService::Hear`.
