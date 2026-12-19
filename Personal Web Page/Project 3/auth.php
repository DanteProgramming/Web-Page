<?php
session_start();
require 'db.php';
header('Content-Type: application/json; charset=utf-8');

if ($_SERVER['REQUEST_METHOD'] === 'GET') {
    $users = [];
    $res = mysqli_query($con, 'SELECT username FROM authorized_users ORDER BY username ASC');
    if ($res) {
        while ($row = mysqli_fetch_assoc($res)) {
            $users[] = $row['username'];
        }
    }

    echo json_encode([
        'authenticated' => !empty($_SESSION['chat_user']),
        'username' => $_SESSION['chat_user'] ?? null,
        'users' => $users,
    ]);
    exit;
}

if ($_SERVER['REQUEST_METHOD'] !== 'POST') {
    http_response_code(405);
    echo json_encode(['error' => 'Method not allowed']);
    exit;
}

$input = json_decode(file_get_contents('php://input'), true);
$action = $input['action'] ?? 'login';

if ($action === 'logout') {
    $_SESSION = [];
    session_destroy();
    echo json_encode(['authenticated' => false]);
    exit;
}

$username = trim($input['username'] ?? '');
$passcode = trim($input['passcode'] ?? '');

if ($username === '' || !preg_match('/^\d{3}$/', $passcode)) {
    http_response_code(401);
    echo json_encode([
        'authenticated' => false,
        'error' => 'User is not authorized',
    ]);
    exit;
}

$stmt = mysqli_prepare(
    $con,
    'SELECT username FROM authorized_users WHERE username = ? AND passcode = ? LIMIT 1'
);
if (!$stmt) {
    http_response_code(500);
    echo json_encode(['error' => 'Query preparation failed: ' . mysqli_error($con)]);
    exit;
}

mysqli_stmt_bind_param($stmt, 'ss', $username, $passcode);
mysqli_stmt_execute($stmt);
$result = mysqli_stmt_get_result($stmt);
$user = mysqli_fetch_assoc($result);
mysqli_stmt_close($stmt);

if (!$user) {
    http_response_code(401);
    echo json_encode([
        'authenticated' => false,
        'error' => 'User is not authorized',
    ]);
    exit;
}

$_SESSION['chat_user'] = $user['username'];

$users = [];
$res = mysqli_query($con, 'SELECT username FROM authorized_users ORDER BY username ASC');
if ($res) {
    while ($row = mysqli_fetch_assoc($res)) {
        $users[] = $row['username'];
    }
}

echo json_encode([
    'authenticated' => true,
    'username' => $user['username'],
    'users' => $users,
]);