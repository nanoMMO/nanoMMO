-- A game master's /ban keeps an account from logging in, which the login
-- server checks with each request, and /unban lets it in again.
ALTER TABLE accounts
  ADD COLUMN banned BOOLEAN NOT NULL DEFAULT FALSE,
  ALGORITHM = INSTANT;

-- What players report about each other with /report, by their characters'
-- ids, which the website lists, newest first, for someone to handle. A
-- character that's deleted leaves its reports on record.
CREATE TABLE reports (
  id INT UNSIGNED NOT NULL AUTO_INCREMENT PRIMARY KEY,
  reporter INT UNSIGNED NOT NULL,
  reported INT UNSIGNED NOT NULL,
  reason VARCHAR(200) NOT NULL,
  reported_at TIMESTAMP NOT NULL DEFAULT CURRENT_TIMESTAMP,
  handled_at TIMESTAMP NULL
);
