-- The name a player gave a skill they designed, from parts in the skills file,
-- whose id holds the parts. A skill learnt from a trainer has none.

ALTER TABLE player_skills
  ADD COLUMN name VARCHAR(20) NULL,
  ALGORITHM = INSTANT;
