-- What players buy in the shop on the website for one of their characters,
-- which a world server hands over in game for its price in gold, as the gold
-- is in the bag that the world saves. A row waits while both times are NULL.
CREATE TABLE deliveries (
  id INT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
  player INT UNSIGNED NOT NULL,
  item INT UNSIGNED NOT NULL,
  count SMALLINT UNSIGNED NOT NULL DEFAULT 1,
  price INT UNSIGNED NOT NULL,
  created_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  delivered_at TIMESTAMP NULL,
  refused_at TIMESTAMP NULL,
  KEY deliveries_waiting (delivered_at, refused_at),
  CONSTRAINT deliveries_player FOREIGN KEY (player)
    REFERENCES players (id) ON DELETE CASCADE
);
