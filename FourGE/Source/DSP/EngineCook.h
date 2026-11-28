#pragma once
// =====================================================================
//  4GE - shared "frame -> engine settings" mappings (one place for the fixed-part engine AND the LANES (LANES_REWORK.md 19):
//  a lane of type HARDCORE reads the same hc_* values from its own frame and runs its own hardcore::Unit).
// =====================================================================
#include "../Parameters/ParamFrame.h"
#include "Tone/HardcoreKick.h"

namespace fge
{
    // every TAIL TYPE HARDCORE setting except ON / LENGTH / BURST (those depend on the kick, set by the caller)
    inline void cookHardcoreFrame (const ParamFrame& f, dsp::hardcore::Settings& h)
    {
        h.source = f.idx (P::hcSrc); h.srcMix = f[P::hcSrcMix];
        h.dropSt = f[P::hcDrop]; h.timeMs = f[P::hcTime]; h.curve = f.idx (P::hcCurve); h.customCurve = f[P::hcCurveAmt];
        h.keyMode = f.idx (P::hcKeyMode); h.fixedNote = f[P::hcRootNote]; h.endSt = f[P::hcEnd]; h.fineCt = f[P::hcFine];
        h.punchMs = f[P::hcPunchLen]; h.bodyMs = f[P::hcBodyLen]; h.punchDb = f[P::hcPunchDb]; h.bodyDb = f[P::hcBodyDb]; h.tailDb = f[P::hcTailDb];
        h.tailDecay = f[P::hcTailDecay]; h.attackMs = f[P::hcAttack];
        h.crOn = f.on (P::hcCrOn); h.crSrc = f.idx (P::hcCrSrc); h.crStartMs = f[P::hcCrStart]; h.crLenMs = f[P::hcCrLen];
        h.crPitchSt = f[P::hcCrPitch]; h.crPitchMode = f.idx (P::hcCrPMode); h.crPitchAmt = f[P::hcCrPAmt]; h.crPitchMs = f[P::hcCrPTime];
        h.crMix = f[P::hcCrMix]; h.crDrive = f[P::hcCrDrive]; h.crAsym = f[P::hcCrAsym];
        h.txType = f.idx (P::hcTxType); h.txMix = f[P::hcTxMix]; h.txLenMs = f[P::hcTxLen];
        h.eqLowDb = f[P::hcEqLowDb]; h.eqLowHz = f[P::hcEqLowHz]; h.eqLmDb = f[P::hcEqLmDb]; h.eqLmHz = f[P::hcEqLmHz]; h.eqMidDb = f[P::hcEqMidDb]; h.eqMidHz = f[P::hcEqMidHz];
        h.eqHmDb = f[P::hcEqHmDb]; h.eqHmHz = f[P::hcEqHmHz]; h.eqHighDb = f[P::hcEqHighDb]; h.eqHighHz = f[P::hcEqHighHz];
        h.d1Db = f[P::hcD1]; h.betweenHz = f[P::hcBtwHz]; h.betweenDb = f[P::hcBtwDb]; h.d2Db = f[P::hcD2]; h.asym = f[P::hcAsym]; h.bias = f[P::hcBias]; h.asymPosDb = f[P::hcAsymPos]; h.asymNegDb = f[P::hcAsymNeg];
        h.holdMs = f[P::hcHold]; h.dropXSt = f[P::hcDropX]; h.msDip = f[P::hcMsDip]; h.msDipAtMs = f[P::hcMsDipAt]; h.msDipLenMs = f[P::hcMsDipLen]; h.msClick = f[P::hcMsClick]; h.msOwn = f.on (P::hcMsOwn); h.clip2Db = f[P::hcClip2]; h.lpHz = f[P::hcLp]; h.fuzzBias = f[P::hcFuzz]; h.harmDb = f[P::hcHarmDb]; h.harmN = f.idx (P::hcHarmN); h.compAmt = f[P::hcComp]; h.compAtkMs = f[P::hcCompAtk]; h.compRelMs = f[P::hcCompRel]; h.clickLenMs = f[P::hcClickLen]; h.clickNoise = f[P::hcClickNoise]; h.clickBal = f[P::hcClickBal]; h.preDecay = f[P::hcPreDecay];
        h.fd1 = { f.on (P::hcFd1On), f[P::hcFd1Pre], f[P::hcFd1Thres], f[P::hcFd1Mix], f[P::hcFd1Post], f.idx (P::hcFd1Mode), f[P::hcFdAsym], f[P::hcFdPos], f[P::hcFdNeg], f[P::hcFdBias] };
        h.outPunchDb = f[P::hcOutPunch]; h.outBodyDb = f[P::hcOutBody]; h.msPost = f.on (P::hcMsPost); h.pnMix = f[P::hcPnMix]; h.pnHoldMs = f[P::hcPnHold]; h.pnLenMs = f[P::hcPnLen]; h.pnHz = f[P::hcPnHz]; h.pnGrain = f[P::hcPnGrain]; h.rvMix = f[P::hcRvMix]; h.rvSrc = f.idx (P::hcRvSrc); h.rvSizeP = f[P::hcRvSize]; h.rvDecayMs = f[P::hcRvDecay]; h.rvPreMs = f[P::hcRvPre]; h.rvDiff = f[P::hcRvDiff]; h.rvLowHz = f[P::hcRvLowCut]; h.rvHighHz = f[P::hcRvHighCut]; h.rvHoldMs = f[P::hcRvHold]; h.rvRelMs = f[P::hcRvRel];
        h.fd2 = { f.on (P::hcFd2On), f[P::hcFd2Pre], f[P::hcFd2Thres], f[P::hcFd2Mix], f[P::hcFd2Post], f.idx (P::hcFd2Mode), 0.f, 0.f, 0.f, 0.f };
        h.clipMode = f.idx (P::hcClipMode); h.clipDb = f[P::hcClip]; h.resample = f[P::hcResample]; h.stages = f.idx (P::hcStages) + 1;
        h.postLowCut = f[P::hcPostLowCut]; h.postBodyDb = f[P::hcPostBody]; h.postMidDb = f[P::hcPostMid];
        h.postCrunchDb = f[P::hcPostCrunch]; h.postCrunchHz = f[P::hcPostCrunchHz]; h.postHighDb = f[P::hcPostHigh];
        h.msMix = f[P::hcMsMix]; h.msTrack = f.idx (P::hcMsTrack); h.msHz = f[P::hcMsHz]; h.msHarm = f[P::hcMsHarm]; h.msWave = f.idx (P::hcMsWave);
        h.msSweepSt = f[P::hcMsSweep]; h.msSweepMs = f[P::hcMsSweepMs]; h.msStartMs = f[P::hcMsStart]; h.msFadeMs = f[P::hcMsFade];
        h.msMotion = f[P::hcMsMotion]; h.msRate = f[P::hcMsRate]; h.outClipDb = f[P::hcOutClip];
    }
}
