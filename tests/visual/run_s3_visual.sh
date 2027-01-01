#!/usr/bin/env bash
# Reproduce the original procedural Mesa visualization, not game footage.
set -euo pipefail
[[ $# -eq 2 ]] || { echo "usage: $0 <compiled procedural_visual binary> <new output directory>" >&2; exit 64; }
bin="$(realpath "$1")"
dest="$2"
mkdir -- "$dest"
dest="$(realpath "$dest")"
raw="$(mktemp --tmpdir="$dest" .rgba.XXXXXX)"
trap 'rm -f -- "$raw"' EXIT
LIBGL_ALWAYS_SOFTWARE=1 LP_NUM_THREADS=2 EGL_PLATFORM=surfaceless "$bin" "$raw" | tee "$dest/procedural_visual_receipt.txt"
test "$(stat -c %s "$raw")" -eq 138240000
ffmpeg -hide_banner -loglevel error -f rawvideo -pixel_format rgba -video_size 320x180 -framerate 60 -i "$raw" -vf 'select=not(mod(n\,60))' -fps_mode vfr -frames:v 10 -threads 1 -n "$dest/frame_%02d.png"
ffmpeg -hide_banner -loglevel error -f rawvideo -pixel_format rgba -video_size 320x180 -framerate 60 -i "$raw" -an -c:v libx264 -preset medium -crf 18 -pix_fmt yuv420p -threads 1 -movflags +faststart -n "$dest/procedural_60fps_10s.mp4"
ffprobe -v error -count_frames -show_entries stream=codec_name,width,height,r_frame_rate,nb_read_frames,duration,codec_type -of json "$dest/procedural_60fps_10s.mp4" | tee "$dest/ffprobe.json"
python3 - "$dest" "$raw" <<'PY'
import hashlib,json,sys
from pathlib import Path
d=Path(sys.argv[1]);src=Path(sys.argv[2])
frames=sorted(d.glob('frame_*.png'))
assert len(frames)==10
for p in frames:
    b=p.read_bytes()
    assert b[:8]==b'\x89PNG\r\n\x1a\n'
    assert tuple(int.from_bytes(b[x:x+4],'big') for x in (16,20))==(320,180)
streams=json.loads((d/'ffprobe.json').read_text())['streams']
assert len(streams)==1 and streams[0]['codec_type']=='video'
assert streams[0]['nb_read_frames']=='600' and streams[0]['r_frame_rate']=='60/1' and float(streams[0]['duration'])==10
def digest(p):
    with p.open('rb') as f:return hashlib.file_digest(f,'sha256').hexdigest()
mp4=d/'procedural_60fps_10s.mp4'
rec={'scope':'original procedural host Mesa GLES visual smoke; not commercial-game or official content fidelity','stream':streams[0],'raw':{'bytes':src.stat().st_size,'sha256':digest(src)},'pngs':[{'name':p.name,'bytes':p.stat().st_size,'sha256':digest(p)} for p in frames],'mp4':{'name':mp4.name,'bytes':mp4.stat().st_size,'sha256':digest(mp4)},'no_audio':True}
(d/'visual_manifest.json').write_text(json.dumps(rec,indent=2)+'\n')
print('10 PNG + 600 actual frames / 60 fps / 10 s verified, no audio')
PY
# Raw input is diagnostic staging only and is removed after verified encoding.
