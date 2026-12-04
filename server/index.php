<?php
// VGM web player music box - serves the EA#5 chain to the TI (via TIPI PI.HTTP)
//
// The players chain-load PI.HTTP://harmlesslion.com/musicbox/RND1, and the
// loader counts up the last character for each following file:
//   RND1      a random visualizer from viz/, next flag forced to >FFFF
//   RND2      picks a random song from songs/, serves its text block (>FF80)
//   RND3-5    the chosen song in 8186 byte chunks loaded from >A000
// RNE works the same as RND, for a second TI behind the same address.
// <SONG>1-5  same, but plays songs/<song>.sbf (name matched ignoring case).
//
// The TI sends nothing to identify itself, so the song chosen at index 2 is
// remembered per client address (and RND/RNE) in state/state.json for a few
// minutes. Anything invalid returns "NO", which the TI treats as an error.

define('ROOT', './musicbox/');
define('VIZ_DIR', ROOT . 'viz/');
define('SONG_DIR', ROOT . 'songs/');
define('STATE_FILE', ROOT . 'state/state.json');

define('STATE_TTL', 300);       // seconds a song choice is remembered
define('CHUNK', 8186);          // 8192 byte file less the 6 byte EA5 header
define('SONG_ADDR', 0xA000);
define('SONG_MAX', 0xFF80 - 0xA000);    // must not reach the text block
define('TEXT_ADDR', 0xFF80);

function fail() {
    header('Content-Type: text/plain');
    header('Cache-Control: no-store');
    echo 'NO';
    exit;
}

function send($data) {
    header('Content-Type: application/octet-stream');
    header('Content-Length: ' . strlen($data));
    header('Cache-Control: no-store');
    echo $data;
    exit;
}

// PROGRAM file: 128 byte TIFILES header, then the EA5 header and data,
// padded to whole 256 byte sectors. The EA5 length word is the data size
// without its 6 byte header (as TI's Editor/Assembler expects).
function ea5file($more, $addr, $data) {
    $body = pack('nnn', $more ? 0xFFFF : 0x0000, strlen($data), $addr) . $data;
    $size = strlen($body);
    $hdr = "\x07TIFILES" . pack('n', intdiv($size + 255, 256)) . "\x01\x00" . chr($size % 256) . "\x00\x00\x00";
    $hdr = str_pad($hdr, 128, "\0");
    $pad = (256 - $size % 256) % 256;
    return $hdr . $body . str_repeat("\0", $pad);
}

// song files that fit below the text block, as basename (no .sbf) => path
function songList() {
    $out = [];
    foreach (glob(SONG_DIR . '*.sbf') ?: [] as $f) {
        $sz = filesize($f);
        if ($sz > 0 && $sz <= SONG_MAX) {
            $out[basename($f, '.sbf')] = $f;
        }
    }
    return $out;
}

// read and update the state under one lock. $fn gets the state array by
// reference and returns its result. Entries past STATE_TTL are dropped.
function withState($fn) {
    $fp = fopen(STATE_FILE, 'c+');
    if (!$fp) fail();
    flock($fp, LOCK_EX);
    $state = json_decode(stream_get_contents($fp), true);
    if (!is_array($state)) $state = [];
    $now = time();
    foreach ($state as $k => $v) {
        if ($now - $v['t'] > STATE_TTL) unset($state[$k]);
    }
    $ret = $fn($state);
    ftruncate($fp, 0);
    rewind($fp);
    fwrite($fp, json_encode($state));
    fflush($fp);
    flock($fp, LOCK_UN);
    fclose($fp);
    return $ret;
}

function remember($key, $song) {
    withState(function (&$state) use ($key, $song) {
        $state[$key] = ['song' => $song, 't' => time()];
    });
}

function recall($key) {
    return withState(function (&$state) use ($key) {
        return isset($state[$key]) ? $state[$key]['song'] : null;
    });
}

// index 1: a random visualizer, with its next-file flag set
function serveViz() {
    $files = array_values(array_filter(glob(VIZ_DIR . '*') ?: [], 'is_file'));
    if (!$files) fail();
    $data = file_get_contents($files[random_int(0, count($files) - 1)]);
    if (strlen($data) < 134 || substr($data, 0, 8) !== "\x07TIFILES") fail();
    $data[128] = "\xFF";
    $data[129] = "\xFF";
    send($data);
}

// index 2: the text block for a song - first 4 lines of <song>.txt, each cut
// to 32 characters and centered, no line ends. Blank if there is no text.
function serveText($path) {
    $lines = [];
    $txt = substr($path, 0, -4) . '.txt';
    if (is_file($txt)) {
        $lines = preg_split('/\r\n|\r|\n/', file_get_contents($txt));
    }
    $block = '';
    for ($i = 0; $i < 4; $i++) {
        $l = isset($lines[$i]) ? $lines[$i] : '';
        $l = preg_replace('/[^\x20-\x7E]/', ' ', $l);
        $l = substr(trim($l), 0, 32);
        $left = intdiv(32 - strlen($l), 2);
        $block .= str_pad(str_repeat(' ', $left) . $l, 32, ' ');
    }
    send(ea5file(true, TEXT_ADDR, $block));
}

// index 3+: the song in chunks, last one ends the chain
function serveChunk($path, $idx) {
    $song = file_get_contents($path);
    $chunks = intdiv(strlen($song) + CHUNK - 1, CHUNK);
    $n = $idx - 3;
    if ($n < 0 || $n >= $chunks) fail();
    send(ea5file($n < $chunks - 1, SONG_ADDR + $n * CHUNK, substr($song, $n * CHUNK, CHUNK)));
}

// ---- request: <name><single digit>
$req = isset($_GET['f']) ? $_GET['f'] : '';
if (!preg_match('/^([A-Za-z0-9_-]{1,40})([0-9])$/', $req, $m)) fail();
$name = $m[1];
$idx = (int)$m[2];
if ($idx < 1 || $idx > 5) fail();

$ip = isset($_SERVER['REMOTE_ADDR']) ? $_SERVER['REMOTE_ADDR'] : '';
$upper = strtoupper($name);

if ($upper === 'RND' || $upper === 'RNE') {
    // random chain - one song per client address and RND/RNE
    $key = $ip . '|' . $upper;
    if ($idx == 1) serveViz();
    if ($idx == 2) {
        $songs = songList();
        if (!$songs) fail();
        $pick = array_rand($songs);
        remember($key, $pick);
        serveText($songs[$pick]);
    }
    $pick = recall($key);
    $songs = songList();
    if ($pick === null || !isset($songs[$pick])) fail();
    serveChunk($songs[$pick], $idx);
}

// a specific song by name (case doesn't matter) - the name is in every
// request, so chunks don't need the state. Index 2 is still recorded as an
// RND choice.
$path = null;
foreach (songList() as $base => $p) {
    if (strtoupper($base) === $upper) {
        $name = $base;
        $path = $p;
        break;
    }
}
if ($path === null) fail();
if ($idx == 1) serveViz();
if ($idx == 2) {
    remember($ip . '|RND', $name);
    serveText($path);
}
serveChunk($path, $idx);
