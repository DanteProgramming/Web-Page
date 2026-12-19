<?php
session_start();
require 'db.php';
header('Content-Type: application/json; charset=utf-8');

if (empty($_SESSION['chat_user'])) {
    echo json_encode(['messages' => []]);
    exit;
}

$currentUser = $_SESSION['chat_user'];
$afterId = filter_input(INPUT_GET, 'after_id', FILTER_VALIDATE_INT, [
    'options' => ['min_range' => 0],
]);
$afterId = $afterId ?: 0;

$stmt = mysqli_prepare(
    $con,
    'SELECT id, sender, recipient, body, created_at
     FROM messages
     WHERE recipient = ? AND id > ?
     ORDER BY id ASC
     LIMIT 100'
);
if (!$stmt) {
    http_response_code(500);
    echo json_encode(['error' => 'Query preparation failed: ' . mysqli_error($con)]);
    exit;
}

mysqli_stmt_bind_param($stmt, 'si', $currentUser, $afterId);
mysqli_stmt_execute($stmt);
$result = mysqli_stmt_get_result($stmt);

$messages = [];
while ($row = mysqli_fetch_assoc($result)) {
    $messages[] = $row;
}

mysqli_stmt_close($stmt);
echo json_encode(['messages' => $messages]);