#!/bin/bash
# Generates the sample media used by engine.py.  usage: media.sh <dir>
set -e; mkdir -p "$1"; cd "$1"; ff="ffmpeg -v error -y -nostdin"; x="-c:v libx264 -preset veryfast -pix_fmt yuv420p"
$ff -f lavfi -i testsrc2=s=1920x1080:r=30:d=8 -f lavfi -i "sine=f=440:r=44100:d=8" $x -g 120 -c:a aac hd.mp4 &
$ff -f lavfi -i "mandelbrot=s=1280x720:r=25" -t 6 -f lavfi -i "sine=f=880:r=48000:d=6" $x -c:a aac -shortest b.mkv &
$ff -f lavfi -i "color=0x00FF00:s=640x360:r=30:d=4,drawbox=x=220:y=80:w=200:h=200:color=red:t=fill" $x green.mp4 &
$ff -f lavfi -i "gradients=s=1080x1920:d=3:r=30" $x tall.mp4 &
$ff -f lavfi -i "sine=f=300:d=12" -c:a libmp3lame music.mp3 &
$ff -f lavfi -i "color=0x3366CC@0.5:s=400x300,format=rgba,drawbox=x=100:y=75:w=200:h=150:color=yellow@1:t=fill:replace=1" -frames:v 1 logo.png &
# frame n has luma 20+n, which makes exact-frame checks possible
$ff -f lavfi -i "color=black:s=320x180:r=30:d=6,format=gray,geq=lum='20+N'" -c:v libx264 -qp 0 -g 90 -bf 2 -pix_fmt yuv420p ramp.mp4 &
cp_u() { $ff -f lavfi -i "color=gray:s=320x180:r=30:d=2" $x "میری ویڈیو é.mp4"; }; cp_u &
( $ff -f lavfi -i "color=blue:s=180x320:r=30:d=2,drawbox=x=0:y=0:w=180:h=160:color=red:t=fill,transpose=2" $x p0.mp4
  $ff -display_rotation -90 -i p0.mp4 -c copy phone.mp4; rm p0.mp4 ) &
c="color=0xE6781E:s=320x180:r=30:d=1"
$ff -f lavfi -i "$c" -c:v libx265 -x265-params log-level=none -pix_fmt yuv420p -tag:v hvc1 c_hevc.mp4 &
$ff -f lavfi -i "$c" -c:v libvpx-vp9 -deadline realtime -pix_fmt yuv420p c_vp9.webm &
$ff -f lavfi -i "$c" -c:v libsvtav1 -preset 12 -pix_fmt yuv420p c_av1.mkv 2>/dev/null &
$ff -f lavfi -i "$c" -c:v mpeg4 -q:v 2 c_mpeg4.avi &
$ff -f lavfi -i "$c" -c:v wmv2 -q:v 2 c_wmv.wmv &
$ff -f lavfi -i "$c" c_gif.gif &
$ff -f lavfi -i "$c" -c:v mjpeg -q:v 2 -pix_fmt yuvj420p c_mjpeg.mov &
$ff -f lavfi -i "$c" -c:v libx265 -x265-params log-level=none -pix_fmt yuv420p10le c_10bit.mkv &
$ff -f lavfi -i "$c" -frames:v 1 -q:v 2 c_jpg.jpg &
$ff -f lavfi -i "$c" -frames:v 1 c_webp.webp &
$ff -f lavfi -i "aevalsrc='0.3*sin(2*PI*t*if(lt(t,2),300,1200))':s=44100:d=4" chirp.wav &
wait
