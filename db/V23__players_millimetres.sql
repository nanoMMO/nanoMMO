-- Where a character stands, in whole millimetres east and south of their
-- land's middle, as the world server keeps it, in place of metres in floats,
-- which lose millimetres a few kilometres out.
ALTER TABLE players
  ADD COLUMN x_mm INT NOT NULL DEFAULT 0 AFTER z,
  ADD COLUMN z_mm INT NOT NULL DEFAULT 0 AFTER x_mm;

UPDATE players SET x_mm = ROUND(x * 1000), z_mm = ROUND(z * 1000);

ALTER TABLE players
  DROP COLUMN x,
  DROP COLUMN z;
