
require 'db.php';




ALTER TABLE messages
  ADD COLUMN recipient VARCHAR(40) NOT NULL DEFAULT '' AFTER sender,
  ADD INDEX idx_messages_recipient_id (recipient, id);