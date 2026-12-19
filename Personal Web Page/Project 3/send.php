<?php
session_start();
require 'db.php';
header('Content-Type: application/json; charset=utf-8');

if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    echo json_encode(['error' => 'Method not allowed']);
    exit;
}

if (empty($_SESSION['chat_user'])) {
    http_response_code(401);
    echo json_encode(['error' => 'User is not authorized']);
    exit;
}

$input = json_decode(file_get_contents('php://input'), true);
$sender    = $_SESSION['chat_user'];
$recipient = trim($input['recipient'] ?? '');
$body      = trim($input['body'] ?? '');

if ($recipient === '' || $body === '') {
    http_response_code(422);
    echo json_encode(['error' => 'Recipient and message are required']);
    exit;
}

$checkStmt = mysqli_prepare(
    $con,
    'SELECT username FROM authorized_users WHERE username = ? LIMIT 1'
);
if (!$checkStmt) {
    http_response_code(500);
    echo json_encode(['error' => 'Query preparation failed: ' . mysqli_error($con)]);
    exit;
}
mysqli_stmt_bind_param($checkStmt, 's', $recipient);
mysqli_stmt_execute($checkStmt);
$checkRes = mysqli_stmt_get_result($checkStmt);
$targetUser = mysqli_fetch_assoc($checkRes);
mysqli_stmt_close($checkStmt);

if (!$targetUser) {
    http_response_code(422);
    echo json_encode(['error' => 'Recipient is not an authorized user']);
    exit;
}

$recipient = $targetUser['username'];
$body = mb_substr($body, 0, 1000);

$stmt = mysqli_prepare(
    $con,
    'INSERT INTO messages (sender, recipient, body) VALUES (?, ?, ?)'
);
if (!$stmt) {
    http_response_code(500);
    echo json_encode(['error' => 'Query preparation failed: ' . mysqli_error($con)]);
    exit;
}

mysqli_stmt_bind_param($stmt, 'sss', $sender, $recipient, $body);
if (!mysqli_stmt_execute($stmt)) {
    http_response_code(500);
    echo json_encode(['error' => 'Failed to save message: ' . mysqli_stmt_error($stmt)]);
    mysqli_stmt_close($stmt);
    exit;
}

$newId = mysqli_insert_id($con);
mysqli_stmt_close($stmt);

http_response_code(201);
echo json_encode(['id' => (int) $newId]);