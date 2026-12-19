<?php
// connect.php - the database connection lives here so every page can just require it

$servername = "sql1.njit.edu";
$username = "dpl6";
$password = "hdRxM7}vo=4arJ=7uJhs";
$dbname = "dpl6";

$con = mysqli_connect($servername, $username, $password, $dbname);
if (mysqli_connect_errno()) {
    echo "Failed to connect to MySQL: " . mysqli_connect_error();
    exit;
}
?>
