-- An admin's account reads the players' reports on the website and marks them
-- handled. An admin is made by hand in MySQL, as with
-- UPDATE accounts SET admin = TRUE WHERE username = 'alice'.
ALTER TABLE accounts
  ADD COLUMN admin BOOLEAN NOT NULL DEFAULT FALSE,
  ALGORITHM = INSTANT;
