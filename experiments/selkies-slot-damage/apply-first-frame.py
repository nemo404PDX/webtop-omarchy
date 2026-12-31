#!/usr/bin/env python3
"""Bounded recovery for Selkies 2.3.0's initial/cleared video decoders.

The static desktop may send an IDR before initial settings clear the decoder.
VIDEO_STARTED acknowledges the pipeline, not a picture. Watch for output only
after a decoder clear or a video-start acknowledgment; never poll in steady
state. The existing rate-limited keyframe request is the recovery mechanism.

Apply to the exact packaged asset or equivalent pinned upstream TS source.
"""
import argparse
import hashlib
from pathlib import Path

p = argparse.ArgumentParser()
mode = p.add_mutually_exclusive_group(required=True)
mode.add_argument("--web", type=Path)
mode.add_argument("--source", type=Path)
a = p.parse_args()

def patch(s, anchor, replacement):
    if s.count(anchor) != 1:
        raise SystemExit(f"unexpected pinned anchor: {anchor[:80]}")
    return s.replace(anchor, replacement, 1)

if a.web:
    path = a.web
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != "6f9c6010aabdc6c5bde6e78ee05145a6248a8a94b42d2487aa9dfb5771cb878c":
        raise SystemExit("unexpected pinned browser asset")
    s = raw.decode()
    # Ve tracks actual video output, not accepted chunks (Ji may go true
    # before a worker produces a picture). Hs clears the stripe decoders.
    s = patch(s, "function Hs(){", """let webtopPictureGeneration=0;function webtopArmPictureRecovery(){const generation=++webtopPictureGeneration,socket=m,output=Ve;if(!socket||socket.readyState!==WebSocket.OPEN||!an(H))return;for(const delay of [750,1750,3250])setTimeout(()=>{if(generation===webtopPictureGeneration&&m===socket&&m?.readyState===WebSocket.OPEN&&k&&!q&&!document.hidden&&!fs&&an(H)&&(Ve<=output||(()=>{const v=document.querySelector('#videoStream');return v&&getComputedStyle(v).display!=="none"&&v.videoWidth===0})())){console.debug("Webtop: requesting keyframe after decoder reset");xl()}},delay)}function Hs(){""")
    s = patch(s, "console.log(`All VNC stripe decoders and metadata cleared.`)}", "console.log(`All VNC stripe decoders and metadata cleared.`),webtopArmPictureRecovery()}")
    anchor = 'else if(a.data===`VIDEO_STARTED`&&!q)pc(),k=!0,window.postMessage({type:`pipelineStatusUpdate`,video:!0},window.location.origin);'
    s = patch(s, anchor, anchor[:-1]+",webtopArmPictureRecovery();")
    anchor = "console.log(`[websockets] Sent initial settings (resolutions are physical) to server:`,t)"
    s = patch(s, anchor, anchor+",webtopArmPictureRecovery()")
else:
    path = a.source / "web/selkies-web-core/selkies-ws-core.ts"
    s = path.read_text()
    s = patch(s, "function clearAllVncStripeDecoders(): void {", """let webtopPictureGeneration = 0;
function webtopArmPictureRecovery(): void {
  const generation = ++webtopPictureGeneration;
  const socket = websocket, output = lastVideoOutputAt;
  if (!socket || socket.readyState !== WebSocket.OPEN || !isVideoEncoder(currentEncoderMode)) return;
  for (const delay of [750, 1750, 3250]) {
    setTimeout(() => {
      if (generation === webtopPictureGeneration && websocket === socket &&
          websocket?.readyState === WebSocket.OPEN && isVideoPipelineActive &&
          !isSharedMode && !document.hidden && !codecRefusalUnanswerable &&
          isVideoEncoder(currentEncoderMode) && (lastVideoOutputAt <= output ||
            (!!videoElement && getComputedStyle(videoElement).display !== "none" &&
              videoElement.videoWidth === 0))) {
        console.debug("Webtop: requesting keyframe after decoder reset");
        requestKeyframe();
      }
    }, delay);
  }
}
function clearAllVncStripeDecoders(): void {""")
    anchor = '  console.log("All VNC stripe decoders and metadata cleared.");'
    s = patch(s, anchor, anchor+"\n  webtopArmPictureRecovery();")
    anchor = """          clearStartVideoWatchdog();
          isVideoPipelineActive = true;
          window.postMessage({ type: 'pipelineStatusUpdate', video: true }, window.location.origin);"""
    s = patch(s, anchor, anchor+"\n          webtopArmPictureRecovery();")
    anchor = "console.log('[websockets] Sent initial settings (resolutions are physical) to server:', settingsToSend);"
    s = patch(s, anchor, anchor+"\n        webtopArmPictureRecovery();")
path.write_text(s)
