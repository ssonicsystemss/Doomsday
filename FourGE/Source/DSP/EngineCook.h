#pragma once
// =====================================================================
//  4GE - shared "frame -> engine settings" mappings (one place for the fixed-part engine AND the LANES (LANES_REWORK.md 19):
//  a lane of type HARDCORE reads the same hc_* values from its own frame and runs its own hardcore::Unit).
// =====================================================================
#include "../Parameters/ParamFrame.h"
#include "Tone/HardcoreKick.h"
#include "Tone/RawTail.h"
#include "Tone/ExpTail.h"
#include "Tone/ZaagTail.h"
#include "Tone/PvcTail.h"
#include "Core/ZaagPunch.h"
#include "Core/RawPunch.h"
#include "Front/Crack.h"
#include "Front/SubPunch.h"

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
    inline void cookRawFrame (const ParamFrame& f, dsp::raw::Settings& r, float lengthMs)
    {
        r.osc1 = f.idx (P::rwOsc1); r.osc2 = f.idx (P::rwOsc2); r.noise = f.idx (P::rwNoise);
        r.osc2Level = f[P::rwOsc2Lvl]; r.osc2St = f[P::rwOsc2St]; r.noiseLevel = f[P::rwNoiseLvl];
        r.startSt = f[P::rwStart]; r.dropMs = f[P::rwDrop]; r.curve = f[P::rwCurve]; r.rootSt = f[P::rwRoot];
        r.preOn = f.on (P::rwPreOn); r.d1On = f.on (P::rwD1On); r.shapeOn = f.on (P::rwShapeOn); r.d2On = f.on (P::rwD2On);
        r.bpOn = f.on (P::rwBpOn); r.d3On = f.on (P::rwD3On); r.postOn = f.on (P::rwPostOn); r.clipOn = f.on (P::rwClipOn);
        r.lowCut = f[P::rwLowCut]; r.preMidDb = f[P::rwPreMid];
        r.d1Type = f.idx (P::rwD1Type); r.d2Type = f.idx (P::rwD2Type); r.d3Type = f.idx (P::rwD3Type);
        r.d1Db = f[P::rwD1Db]; r.d2Db = f[P::rwD2Db]; r.d3Db = f[P::rwD3Db];
        r.growlHz = f[P::rwGrowlHz]; r.growlDb = f[P::rwGrowlDb]; r.growlQ = f[P::rwGrowlQ];
        r.postLowCut = f[P::rwPostLowCut]; r.postHighDb = f[P::rwPostHigh]; r.clipHard = f[P::rwClipHard];
        r.fltShape = f.idx (P::rwFltShape); r.sync = f.idx (P::rwSync);
        r.fltStart = f[P::rwFltStart]; r.fltEnd = f[P::rwFltEnd]; r.fltMid = f[P::rwFltMid]; r.fltReso = f[P::rwFltReso];
        r.fltSpeed = f[P::rwFltSpeed]; r.fltTimeMs = f[P::rwFltTime]; r.fltCurve = f[P::rwFltCurve]; r.fltMix = f[P::rwFltMix];
        r.bodyEndMs = f[P::bodyLen];
        r.growl = f[P::rwGrowl]; r.crunch = f[P::rwCrunch];
        r.mDrive = f[P::tlDrive]; r.mTone = f[P::tlTone]; r.mMove = f[P::tlMove]; r.mReso = f[P::tlReso];
        r.mDensity = f[P::tlDensity]; r.mSpace = f[P::tlSpace]; r.mChaos = f[P::tlChaos]; r.mWidth = f[P::tlWidth];
        r.verb = f[P::rwVerb]; r.verbSize = f[P::rwVerbSize]; r.verbDecay = f[P::rwVerbDecay]; r.verbDamp = f[P::rwVerbDamp];
        r.verbPre = f[P::rwVerbPre]; r.verbLowCut = f[P::rwVerbLowCut];
        r.sub = f[P::rwSub]; r.subHz = f[P::rwSubHz]; r.width = f[P::rwWidth];
        r.lengthMs = lengthMs; r.attackMs = f[P::rwAttack]; r.body = f[P::rwBody]; r.decay = f[P::rwDecay]; r.fade = f[P::rwFade];
    }

    inline void cookExpFrame (const ParamFrame& f, dsp::exper::Settings& e, float lengthMs)
    {
        e.osc = f.idx (P::exOsc); e.wtPos = f[P::exWtPos]; e.oscLevel = f[P::exOscLvl];
        e.fmLevel = f[P::exFmLvl]; e.fmAmount = f[P::exFmAmt]; e.fmRatio = f[P::exFmRatio];
        e.noise = f.idx (P::exNoise); e.noiseLevel = f[P::exNoiseLvl]; e.ringRatio = f[P::exRingRatio];
        e.pitchCurve = f.idx (P::exPCurve); e.startSt = f[P::exStart]; e.endSt = f[P::exEnd]; e.midSt = f[P::exMid]; e.range = f[P::exRange];
        e.pitchMs = f[P::exPTime]; e.pitchCurveAmt = f[P::exPShape]; e.pmRate = f[P::exPmRate]; e.pmDepth = f[P::exPmDepth]; e.rootSt = f[P::exRoot];
        { auto& q = e.slot[0]; q.type = f.idx (P::exS1Type); q.mix = f[P::exS1Mix]; q.amount = f[P::exS1Amt]; q.param = f[P::exS1Par]; q.modSrc = f.idx (P::exS1Mod); q.modDepth = f[P::exS1Depth]; }
        { auto& q = e.slot[1]; q.type = f.idx (P::exS2Type); q.mix = f[P::exS2Mix]; q.amount = f[P::exS2Amt]; q.param = f[P::exS2Par]; q.modSrc = f.idx (P::exS2Mod); q.modDepth = f[P::exS2Depth]; }
        { auto& q = e.slot[2]; q.type = f.idx (P::exS3Type); q.mix = f[P::exS3Mix]; q.amount = f[P::exS3Amt]; q.param = f[P::exS3Par]; q.modSrc = f.idx (P::exS3Mod); q.modDepth = f[P::exS3Depth]; }
        { auto& q = e.slot[3]; q.type = f.idx (P::exS4Type); q.mix = f[P::exS4Mix]; q.amount = f[P::exS4Amt]; q.param = f[P::exS4Par]; q.modSrc = f.idx (P::exS4Mod); q.modDepth = f[P::exS4Depth]; }
        { auto& q = e.slot[4]; q.type = f.idx (P::exS5Type); q.mix = f[P::exS5Mix]; q.amount = f[P::exS5Amt]; q.param = f[P::exS5Par]; q.modSrc = f.idx (P::exS5Mod); q.modDepth = f[P::exS5Depth]; }
        { auto& q = e.slot[5]; q.type = f.idx (P::exS6Type); q.mix = f[P::exS6Mix]; q.amount = f[P::exS6Amt]; q.param = f[P::exS6Par]; q.modSrc = f.idx (P::exS6Mod); q.modDepth = f[P::exS6Depth]; }
        { auto& q = e.slot[6]; q.type = f.idx (P::exS7Type); q.mix = f[P::exS7Mix]; q.amount = f[P::exS7Amt]; q.param = f[P::exS7Par]; q.modSrc = f.idx (P::exS7Mod); q.modDepth = f[P::exS7Depth]; }
        { auto& q = e.slot[7]; q.type = f.idx (P::exS8Type); q.mix = f[P::exS8Mix]; q.amount = f[P::exS8Amt]; q.param = f[P::exS8Par]; q.modSrc = f.idx (P::exS8Mod); q.modDepth = f[P::exS8Depth]; }
        e.lfo1Rate = f[P::exLfo1]; e.lfo2Rate = f[P::exLfo2]; e.rndRate = f[P::exRndRate];
        e.curve0 = f[P::exCurve0]; e.curve1 = f[P::exCurve1]; e.curve2 = f[P::exCurve2]; e.fixedSeed = f.idx (P::exSeed) == 0;
        e.fmMod = f[P::exFmMod]; e.fsMod = f[P::exFsMod];
        e.mDrive = f[P::tlDrive]; e.mTone = f[P::tlTone]; e.mMove = f[P::tlMove]; e.mReso = f[P::tlReso];
        e.mDensity = f[P::tlDensity]; e.mSpace = f[P::tlSpace]; e.mChaos = f[P::tlChaos]; e.mWidth = f[P::tlWidth];
        e.sub = f[P::exSub]; e.subHz = f[P::exSubHz]; e.width = f[P::exWidth]; e.drive = f[P::exDrive];
        e.lengthMs = lengthMs; e.attackMs = f[P::exAttack]; e.body = f[P::exBody]; e.decay = f[P::exDecay]; e.fade = f[P::exFade];
    }

    inline void cookZaagFrame (const ParamFrame& f, dsp::zaag::Settings& z)
    {
        z.variant = f.idx (P::zgVariant);
        z.highSaw = f[P::zgSawbLevel]; z.startSt = f[P::zgStart]; z.dropMs = f[P::zgDrop]; z.curve = f[P::zgCurve]; z.rootSt = f[P::zgRoot];
        z.lowCtrl = f[P::zgLowCtrl]; z.fundDb = f[P::zgS1Fund]; z.midHz = f[P::zgS1MidHz]; z.midDb = f[P::zgS1Mid]; z.lowCut = f[P::zgS1LowCut];
        z.d1Db = f[P::zgS1Drive]; z.d1Asym = f[P::zgS1Asym]; z.d1Hard = f[P::zgS1Curve]; z.d1Mix = f[P::zgS1Mix];
        z.shelfDb = f[P::zgEqmShelf]; z.motionDepth = f[P::zgEqmDepth]; z.motionTime = f[P::zgEqmTime]; z.d2Db = f[P::zgS2Drive];
        z.swDb = f[P::zgPeak]; z.swQ = f[P::zgPeakQ]; z.swStart = f[P::zgSwStart]; z.swPlateau = f[P::zgSwPlateau]; z.swEnd = f[P::zgSwEnd];
        z.swHold = f[P::zgSwHold]; z.swReopen = f[P::zgSwReopen];
        z.rsnMode = f.idx (P::zgRsnMode); z.rsnPos = f.idx (P::zgRsnPos); z.rsnFreq = f[P::zgRsnFreq]; z.rsnReso = f[P::zgRsnReso];
        z.rsnWidth = f[P::zgRsnWidth]; z.rsnMix = f[P::zgRsnMix];
        z.d3Type = f.idx (P::zgS3Type); z.d3Db = f[P::zgDrive]; z.d3Preamp = f[P::zgS3Preamp]; z.d3Asym = f[P::zgS3Asym]; z.d3Mix = f[P::zgS3Mix];
        z.distEnv = f[P::zgDistEnv]; z.dirt = f[P::zgDirt]; z.dirtHz = f[P::zgDirtTone];
        z.subPush = f[P::zgSquash]; z.lmCut = f[P::zgLmCut]; z.highEnh = f[P::zgFinalTone]; z.press = f[P::zgPress]; z.knee = f[P::zgKnee];
        z.sideCut = f[P::zgSideCut]; z.sideBoostHz = f[P::zgSideBoostHz]; z.sideBoost = f[P::zgSideBoost]; z.width = f[P::zgWidth]; z.hverb = f[P::zgHverb];
        z.subSrc = f.idx (P::zgSubSrc); z.sub = f[P::zgSub]; z.subFreq = f[P::zgSubFreq]; z.subDecay = f[P::zgSubDecay];
        z.zaag = f[P::zgZaag]; z.drive = f[P::zgGrit]; z.resonance = f[P::zgResonance]; z.movement = f[P::zgMovement]; z.bass = f[P::zgBass];
        z.stereo = f[P::zgStereo]; z.crush = f[P::zgCrush]; z.character = f[P::zgCharacter];
        z.attackMs = f[P::zgAttack]; z.body = f[P::zgBody]; z.decay = f[P::zgDecay]; z.fade = f[P::zgFade];
    }

    inline void cookZaagPunchFrame (const ParamFrame& f, dsp::zaagpunch::Settings& zp)
    {
        zp.click = f[P::zgClick]; zp.piep = f[P::zgPiep]; zp.piepHz = f[P::zgPiepHz]; zp.piepMs = f[P::zgPiepMs];
        zp.trask = f[P::zgTrask]; zp.traskDelay = f[P::zgTraskDelay]; zp.traskMs = f[P::zgTraskMs]; zp.traskTone = f[P::zgTraskTone];
        zp.pup = f[P::zgPup]; zp.pupHz = f[P::zgPupHz]; zp.pupMs = f[P::zgPupMs]; zp.pupOct = f[P::zgPupOct]; zp.pupDrive = f[P::zgPupDrive];
        zp.thump = f[P::zgThump]; zp.thumpHz = f[P::zgThumpHz]; zp.thumpMs = f[P::zgThumpMs]; zp.thumpDriveDb = f[P::zgThumpDrive];
        zp.verb = f[P::zgVerb]; zp.verbDecayMs = f[P::zgVerbDecay]; zp.verbSize = f[P::zgVerbSize]; zp.sendMs = f[P::zgVerbSend]; zp.preMs = f[P::zgVerbPre];
        zp.gateMs = f[P::zgVerbGate]; zp.dampHz = f[P::zgVerbDamp]; zp.verbLowCut = f[P::zgVerbLowCut];
    }

    inline void cookPvcTailFrame (const ParamFrame& f, dsp::pvctail::Settings& pt, float bpm)
    {
        pt.source = f.idx (P::ptSource); pt.startSt = f[P::ptStart]; pt.holdMs = f[P::ptHold]; pt.dropMs = f[P::ptDropTime];
        pt.rootSt = f[P::ptRoot]; pt.slideSt = f[P::ptSlide];
        pt.resHz = f[P::ptResFreq]; pt.resQ = f[P::ptResQ]; pt.resAmt = f[P::ptResAmount];
        pt.revSize = f[P::ptRevSize]; pt.revDecayMs = f[P::ptRevDecay]; pt.preMs = f[P::ptRevPre]; pt.highCut = f[P::ptRevCut]; pt.wet = f[P::ptRevWet];
        pt.comp = f[P::gtComp]; pt.drive1Db = f[P::ptDrive1]; pt.clip = f[P::ptClip]; pt.drive2Db = f[P::ptDrive2]; pt.asym = f[P::ptAsym];
        pt.gateMode = f.idx (P::gtGate); pt.curve = f.idx (P::ptGateCurve); pt.div = f.idx (P::gtGateDiv);
        pt.gateMs = f[P::gtGateLen]; pt.depth = f[P::gtGateDepth]; pt.movement = f[P::ptMovement]; pt.bpm = bpm;
        pt.filterHz = f[P::gtFilter]; pt.reso = f[P::gtReso]; pt.moveHz = f[P::gtMoveRate]; pt.moveDepth = f[P::gtMoveDepth];
        pt.low = f[P::ptLow]; pt.lowMid = f[P::ptLowMid]; pt.mid = f[P::ptMid]; pt.high = f[P::ptHigh];
        pt.monoBelow = f[P::ptMonoBelow]; pt.width = f[P::ptWidth]; pt.side = f[P::ptSide];
        pt.delayMs = f[P::ptDelay]; pt.attackMs = f[P::ptAttack]; pt.lengthMs = f[P::ptLength]; pt.fadeMs = f[P::ptFade]; pt.growDb = f[P::ptGrow];
    }

    inline void cookRawPunchFrame (const ParamFrame& f, dsp::rawpunch::Settings& q)
    {
        q.type = f.idx (P::rpType);
        q.crunchOn = f.on (P::cnOn); q.crunch = f[P::cnCrunch]; q.grit = f[P::cnGrit];   // DYNAMIC DISTORTED CRUNCH
        q.crunchTone = f[P::cnTone]; q.bodyFollow = f[P::cnFollow];
        q.crunchOffsetMs = f[P::cnOffset]; q.crunchTube = f[P::cnTube];
        q.cnSrc = f.idx (P::cnSrc); q.cnSrcMix = f[P::cnSrcMix]; q.cnPitchOff = f[P::cnPitchOff]; q.cnPhaseDeg = f[P::cnPhase];   // RAW CRUNCH spec
        q.cnAttackMs = f[P::cnAttack]; q.cnDecayMs = f[P::cnDecay]; q.cnLowCut = f[P::cnLowCut]; q.cnBodyLimit = f[P::cnBodyLimit];
        q.cnMidBoost = f[P::cnMidBoost]; q.cnHighCut = f[P::cnHighCut]; q.cnPreEmph = f[P::cnPreEmph]; q.cnWs = f.idx (P::cnWs);
        q.cnClip = f[P::cnClip]; q.cnDistMix = f[P::cnDistMix];
        q.bodyStartMs = f[P::bodyAmpDelay]; q.bodyEndMs = f[P::bodyAmpDelay] + f[P::bodyLen];
        if (q.type == 0)
        {
        q.snap = f[P::rcSnap]; q.crack = f[P::rcCrack]; q.crackDecayMs = f[P::rcCrackDecay]; q.coupling = f[P::rcCoupling];
        q.startHz = f[P::rcStart]; q.dropMs = f[P::rcDrop]; q.endSt = f[P::rcEnd]; q.decayMs = f[P::rcDecay]; q.driveDb = f[P::rcDrive];
        q.density = f[P::rcDensity]; q.crackHz = f[P::rcCrackHz];
        }
        else
        {
        q.snap = f[P::rkSnap]; q.crack = f[P::rkCrack]; q.crackDecayMs = f[P::rkCrackDecay]; q.coupling = f[P::rkCoupling];
        q.startHz = f[P::rkStart]; q.dropMs = f[P::rkDrop]; q.endSt = f[P::rkEnd]; q.decayMs = f[P::rkDecay]; q.driveDb = f[P::rkDrive];
        q.density = f[P::rkDensity]; q.edge = f[P::rkEdge]; q.tone = f[P::rkTone]; q.dynamic = f[P::rkDynamic];
        }
    }
    inline void cookCrackFrame (const ParamFrame& f, dsp::front::CrackSettings& cr)
    {
        auto dbGain = [] (float db) { return db <= -59.9f ? 0.f : std::pow (10.f, db / 20.f); };
        cr.gain = dbGain (f[P::ckLevel]); cr.cracking = f.idx (P::rpType) == 1;
        cr.snap = f[P::ckSnap]; cr.crack = f[P::ckCrack]; cr.density = f[P::ckDensity]; cr.edge = f[P::ckEdge]; cr.coupling = f[P::ckCoupling];
        cr.snapLenMs = f[P::ckSnapLen]; cr.snapTone = f[P::ckSnapTone]; cr.snapBody = f[P::ckSnapBody]; cr.snapEdge = f[P::ckSnapEdge];
        cr.pitchMode = f.idx (P::ckPitchMode); cr.pitchSt = f[P::ckPitch]; cr.fixedHz = f[P::ckToneHz]; cr.pitchMod = f[P::ckPitchMod];
        cr.srcPunch = f[P::ckSrcPunch]; cr.srcTrans = f[P::ckSrcTrans]; cr.srcNoise = f[P::ckSrcNoise];
        cr.attackMs = f[P::ckAttack]; cr.decayMs = f[P::ckDecay]; cr.sustain = f[P::ckSustain]; cr.releaseMs = f[P::ckRelease]; cr.lengthMs = f[P::ckLength];
        cr.driveDb = f[P::ckDrive]; cr.shape = f.idx (P::ckShape); cr.clip = f[P::ckClip]; cr.lowDb = f[P::ckLow]; cr.midDb = f[P::ckMid]; cr.highDb = f[P::ckHigh];
        cr.bodyStartMs = f[P::bodyAmpDelay] + f[P::bodyAttack];
        cr.model = f.idx (P::ckModel); cr.source = f.idx (P::ckSource); cr.ws = f.idx (P::ckWs);          // TRANSIENT CRACK (owner REWORK)
        cr.raw = f[P::ckRaw]; cr.position = f[P::ckPosition]; cr.width = f[P::ckWidth]; cr.pitchOff = f[P::ckPitchOff]; cr.pitchEnv = f[P::ckPitchEnv];
        cr.asym = f[P::ckAsym]; cr.bpHz = f[P::ckBpHz]; cr.bpWidth = f[P::ckBpWidth]; cr.bpRes = f[P::ckBpRes]; cr.cbody = f[P::ckBody];
        cr.punchAmt = f[P::punchLevel] <= -59.9f ? 0.f : juce::jlimit (0.f, 1.25f, dbGain (f[P::punchLevel]));   // CRACK follows the PUNCH
        cr.listen = f.idx (P::ckListen);
        cr.rvOn = f.on (P::ckRvOn); cr.rvRoute = f.idx (P::ckRvRoute); cr.rvMix = f[P::ckRvMix]; cr.rvSize = f[P::ckRvSize];   // CRACK REVERB
        cr.rvDecayMs = f[P::ckRvDecay]; cr.rvPreMs = f[P::ckRvPre]; cr.rvEarly = f[P::ckRvEarly]; cr.rvLate = f[P::ckRvLate];
        cr.rvDiffusion = f[P::ckRvDiff]; cr.rvDamping = f[P::ckRvDamp]; cr.rvDrive = f[P::ckRvDrive]; cr.rvDriveType = f.idx (P::ckRvDriveType);
        cr.rvGate = f.on (P::ckRvGate); cr.rvHpHz = f[P::ckRvHp]; cr.rvLpHz = f[P::ckRvLp]; cr.rvRes = f[P::ckRvRes];
        cr.hiGainDb = f[P::ckHiGain]; cr.hiHz = f[P::ckHiFreq];
        cr.move.sweep = f[P::ckMvSweep]; cr.move.flange = f[P::ckMvFlange]; cr.move.phaser = f[P::ckMvPhaser];     // CRACK MOVEMENT
        cr.move.pitchSt = f[P::ckMvPitch]; cr.move.rateHz = f[P::ckMvRate]; cr.move.timeMs = f[P::ckMvTime];
    }
}
