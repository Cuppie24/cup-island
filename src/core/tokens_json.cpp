#include "core/tokens_json.h"

#include "core/json_reader.h"

#include <cmath>
#include <set>
#include <sstream>
#include <type_traits>
#include <variant>

namespace cup {
namespace {

// --- Field table: JSON name <-> Tokens member ------------------------------

using Member = std::variant<float Tokens::*, Vec2 Tokens::*, Ms Tokens::*, std::size_t Tokens::*, Bezier Tokens::*, Color Tokens::*>;

struct Field {
    const char* name;
    Member member;
    bool startsGroup = false; // blank line before it in toJson()
};

const Field kFields[] = {
    { "canvasSize", &Tokens::canvas },
    { "islandScale", &Tokens::islandScale },
    { "idleSize", &Tokens::idleSize, true },
    { "compactSize", &Tokens::compactSize },
    { "alertSize", &Tokens::alertSize },
    { "expandedSize", &Tokens::expandedSize },
    { "receptiveSize", &Tokens::receptiveSize },
    { "hiddenSize", &Tokens::hiddenSize },
    { "maxCornerRadius", &Tokens::maxCornerRadius },
    { "flareRadius", &Tokens::flareRadius },
    { "compactInset", &Tokens::compactInset, true },
    { "alertPadding", &Tokens::alertPadding },
    { "expandedPadding", &Tokens::expandedPadding },
    { "narrowRowWidth", &Tokens::narrowRowWidth },
    { "listCardInset", &Tokens::listCardInset },
    { "listCardWidth", &Tokens::listCardWidth },
    { "listCardVerticalInset", &Tokens::listCardVerticalInset },
    { "listCardVisibleRows", &Tokens::listCardVisibleRows },
    { "searchCardWidth", &Tokens::searchCardWidth },
    { "wideCardWidth", &Tokens::wideCardWidth },
    { "searchInputHeight", &Tokens::searchInputHeight },
    { "searchInputFontSize", &Tokens::searchInputFontSize },
    { "resultIconSize", &Tokens::resultIconSize },
    { "resultFontSize", &Tokens::resultFontSize },
    { "resultDetailFontSize", &Tokens::resultDetailFontSize },
    { "windowSmallSize", &Tokens::windowSmallSize, true },
    { "windowMediumSize", &Tokens::windowMediumSize },
    { "windowLargeSize", &Tokens::windowLargeSize },
    { "windowExtraLargeSize", &Tokens::windowExtraLargeSize },
    { "windowMinSize", &Tokens::windowMinSize },
    { "settingsWindowMinSize", &Tokens::settingsWindowMinSize },
    { "pomodoroWindowMinSize", &Tokens::pomodoroWindowMinSize },
    { "windowIslandGap", &Tokens::windowIslandGap },
    { "windowCascade", &Tokens::windowCascade },
    { "windowTitleBarHeight", &Tokens::windowTitleBarHeight },
    { "windowChromeButtonWidth", &Tokens::windowChromeButtonWidth },
    { "windowChromeGlyphSize", &Tokens::windowChromeGlyphSize },
    { "windowSidebarWidth", &Tokens::windowSidebarWidth },
    { "windowSidebarInset", &Tokens::windowSidebarInset },
    { "windowSidebarHeader", &Tokens::windowSidebarHeader },
    { "windowNavHeight", &Tokens::windowNavHeight },
    { "windowPageMaxWidth", &Tokens::windowPageMaxWidth },
    { "windowNavRadius", &Tokens::windowNavRadius },
    { "windowCentredSidebarWidth", &Tokens::windowCentredSidebarWidth },
    { "windowCentredPageMaxWidth", &Tokens::windowCentredPageMaxWidth },
    { "windowRailWidth", &Tokens::windowRailWidth },
    { "windowHeadingHeight", &Tokens::windowHeadingHeight },
    { "windowHeadingLift", &Tokens::windowHeadingLift },
    { "windowNavPadding", &Tokens::windowNavPadding },
    { "windowNavGap", &Tokens::windowNavGap },
    { "windowHeadingToggleNudge", &Tokens::windowHeadingToggleNudge },
    { "windowHeroFontSize", &Tokens::windowHeroFontSize },
    { "windowHeroLineHeight", &Tokens::windowHeroLineHeight },
    { "windowHeroFontWeight", &Tokens::windowHeroFontWeight },
    { "windowHeroTightening", &Tokens::windowHeroTightening },
    { "windowDigitsFontSize", &Tokens::windowDigitsFontSize },
    { "windowDigitsFontWeight", &Tokens::windowDigitsFontWeight },
    { "windowDialSize", &Tokens::windowDialSize },
    { "windowDialThickness", &Tokens::windowDialThickness },
    { "windowDialGap", &Tokens::windowDialGap },
    { "windowStageButtonSize", &Tokens::windowStageButtonSize },
    { "windowStageButtonGlyph", &Tokens::windowStageButtonGlyph },
    { "windowStagePrimarySize", &Tokens::windowStagePrimarySize },
    { "windowStagePrimaryGlyph", &Tokens::windowStagePrimaryGlyph },
    { "windowStageReference", &Tokens::windowStageReference },
    { "windowStageMaxScale", &Tokens::windowStageMaxScale },
    { "windowStageGap", &Tokens::windowStageGap },
    { "windowFloatButtonGlyph", &Tokens::windowFloatButtonGlyph },
    { "windowFloatPrimaryGlyph", &Tokens::windowFloatPrimaryGlyph },
    { "windowFloatDividerMargin", &Tokens::windowFloatDividerMargin },
    { "windowFloatShadowBlur", &Tokens::windowFloatShadowBlur },
    { "windowFloatHoverShadowBlur", &Tokens::windowFloatHoverShadowBlur },
    { "windowFloatHeight", &Tokens::windowFloatHeight },
    { "windowFloatInset", &Tokens::windowFloatInset },
    { "windowFloatRingSize", &Tokens::windowFloatRingSize },
    { "windowFloatPaddingStart", &Tokens::windowFloatPaddingStart },
    { "windowFloatPaddingEnd", &Tokens::windowFloatPaddingEnd },
    { "windowFloatGap", &Tokens::windowFloatGap },
    { "windowFloatButtonGap", &Tokens::windowFloatButtonGap },
    { "windowFloatDividerHeight", &Tokens::windowFloatDividerHeight },
    { "windowCardMinWidth", &Tokens::windowCardMinWidth },
    { "windowCardPadding", &Tokens::windowCardPadding },
    { "windowCardRadius", &Tokens::windowCardRadius },
    { "windowDragHandleWidth", &Tokens::windowDragHandleWidth },
    { "windowDragHandleHeight", &Tokens::windowDragHandleHeight },
    { "windowDragLineWidth", &Tokens::windowDragLineWidth },
    { "windowDragLineThickness", &Tokens::windowDragLineThickness },
    { "windowDragHandleTop", &Tokens::windowDragHandleTop },
    { "windowDropOutlineWidth", &Tokens::windowDropOutlineWidth },
    { "windowDialogWidth", &Tokens::windowDialogWidth },
    { "windowDialogPadding", &Tokens::windowDialogPadding },
    { "dashedBorderWidth", &Tokens::dashedBorderWidth },
    { "windowHeaderBarHeight", &Tokens::windowHeaderBarHeight },
    { "windowCardGap", &Tokens::windowCardGap },
    { "windowPagePadding", &Tokens::windowPagePadding },
    { "listCardMinHeight", &Tokens::listCardMinHeight },
    { "expandedArtSize", &Tokens::expandedArtSize },
    { "smallCoverSize", &Tokens::smallCoverSize },
    { "widePillWidth", &Tokens::widePillWidth },
    { "slotGap", &Tokens::slotGap },
    { "rowSpacing", &Tokens::rowSpacing },
    { "itemSpacing", &Tokens::itemSpacing },
    { "looseItemSpacing", &Tokens::looseItemSpacing },
    { "titleFontSize", &Tokens::titleFontSize },
    { "bodyFontSize", &Tokens::bodyFontSize },
    { "captionFontSize", &Tokens::captionFontSize },
    { "displayFontSize", &Tokens::displayFontSize },
    { "heroFontSize", &Tokens::heroFontSize },
    { "cardTitleFontSize", &Tokens::cardTitleFontSize },
    { "heroLineHeight", &Tokens::heroLineHeight },
    { "headingFontSize", &Tokens::headingFontSize },
    { "pageTitleFontSize", &Tokens::pageTitleFontSize },
    { "inputFontSize", &Tokens::inputFontSize },
    { "titleFontWeight", &Tokens::titleFontWeight },
    { "bodyFontWeight", &Tokens::bodyFontWeight },
    { "captionFontWeight", &Tokens::captionFontWeight },
    { "displayFontWeight", &Tokens::displayFontWeight },
    { "heroFontWeight", &Tokens::heroFontWeight },
    { "cardTitleFontWeight", &Tokens::cardTitleFontWeight },
    { "lyricFontSize", &Tokens::lyricFontSize },
    { "lyricFontWeight", &Tokens::lyricFontWeight },
    { "lyricSungFontSize", &Tokens::lyricSungFontSize },
    { "lyricSungFontWeight", &Tokens::lyricSungFontWeight },
    { "wheelValueFontSize", &Tokens::wheelValueFontSize },
    { "wheelValueFontWeight", &Tokens::wheelValueFontWeight },
    { "wheelPickedFontSize", &Tokens::wheelPickedFontSize },
    { "wheelPickedFontWeight", &Tokens::wheelPickedFontWeight },
    { "headingFontWeight", &Tokens::headingFontWeight },
    { "pageTitleFontWeight", &Tokens::pageTitleFontWeight },
    { "textContrast", &Tokens::textContrast },
    { "windowTextContrast", &Tokens::windowTextContrast },
    { "windowIconEmbolden", &Tokens::windowIconEmbolden },
    { "windowCheckboxStroke", &Tokens::windowCheckboxStroke },
    { "iconSize", &Tokens::iconSize },
    { "windowTitleFontSize", &Tokens::windowTitleFontSize },
    { "windowBodyFontSize", &Tokens::windowBodyFontSize },
    { "windowCaptionFontSize", &Tokens::windowCaptionFontSize },
    { "windowTitleFontWeight", &Tokens::windowTitleFontWeight },
    { "windowBodyFontWeight", &Tokens::windowBodyFontWeight },
    { "windowCaptionFontWeight", &Tokens::windowCaptionFontWeight },
    { "buttonSize", &Tokens::buttonSize },
    { "primaryButtonSize", &Tokens::primaryButtonSize },
    { "primaryGlyphSize", &Tokens::primaryGlyphSize },
    { "compactPrimaryButtonSize", &Tokens::compactPrimaryButtonSize },
    { "compactPrimaryGlyphSize", &Tokens::compactPrimaryGlyphSize },
    { "playGlyphNudge", &Tokens::playGlyphNudge },
    { "dividerThickness", &Tokens::dividerThickness },
    { "toastPadding", &Tokens::toastPadding },
    { "toastBarHeight", &Tokens::toastBarHeight },
    { "toastPressScale", &Tokens::toastPressScale },
    { "toastStackMax", &Tokens::toastStackMax },
    { "toastStackGap", &Tokens::toastStackGap },
    { "menuMinWidth", &Tokens::menuMinWidth },
    { "menuMaxWidth", &Tokens::menuMaxWidth },
    { "menuItemHeight", &Tokens::menuItemHeight },
    { "menuPadding", &Tokens::menuPadding },
    { "menuItemInset", &Tokens::menuItemInset },
    { "menuRadius", &Tokens::menuRadius },
    { "menuGap", &Tokens::menuGap },
    { "menuLineGap", &Tokens::menuLineGap },
    { "dialInset", &Tokens::dialInset },
    { "groupGap", &Tokens::groupGap },
    { "primaryHoverOpacity", &Tokens::primaryHoverOpacity },
    { "smallButtonSize", &Tokens::smallButtonSize },
    { "revealGlyphSize", &Tokens::revealGlyphSize },
    { "inputHeight", &Tokens::inputHeight },
    { "iconFieldHeight", &Tokens::iconFieldHeight },
    { "listItemPadding", &Tokens::listItemPadding },
    { "listItemInset", &Tokens::listItemInset },
    { "listItemTextInset", &Tokens::listItemTextInset },
    { "sectionGap", &Tokens::sectionGap },
    { "groupItemPadding", &Tokens::groupItemPadding },
    { "groupRadius", &Tokens::groupRadius },
    { "keyCapHeight", &Tokens::keyCapHeight },
    { "keyCapPadding", &Tokens::keyCapPadding },
    { "keyCapGap", &Tokens::keyCapGap },
    { "keyCapRadius", &Tokens::keyCapRadius },
    { "segmentHeight", &Tokens::segmentHeight },
    { "segmentInset", &Tokens::segmentInset },
    { "segmentPadding", &Tokens::segmentPadding },
    { "editInset", &Tokens::editInset },
    { "buttonLabelPadding", &Tokens::buttonLabelPadding },
    { "buttonGlyphSize", &Tokens::buttonGlyphSize },
    { "pillButtonHeight", &Tokens::pillButtonHeight },
    { "pillButtonPadding", &Tokens::pillButtonPadding },
    { "pillGlyphSize", &Tokens::pillGlyphSize },
    { "pillGlyphGap", &Tokens::pillGlyphGap },
    { "chipPadding", &Tokens::chipPadding },
    { "chipDotSize", &Tokens::chipDotSize },
    { "chipGap", &Tokens::chipGap },
    { "buttonPressScale", &Tokens::buttonPressScale },
    { "progressHeight", &Tokens::progressHeight },
    { "progressHitHeight", &Tokens::progressHitHeight },
    { "levelBarWidth", &Tokens::levelBarWidth },
    { "overTopFade", &Tokens::overTopFade },
    { "openButtonPadding", &Tokens::openButtonPadding },
    { "progressKnobSize", &Tokens::progressKnobSize },
    { "progressWaveLength", &Tokens::progressWaveLength },
    { "progressWaveAmplitude", &Tokens::progressWaveAmplitude },
    { "progressWaveTaper", &Tokens::progressWaveTaper },
    { "progressWaveSlip", &Tokens::progressWaveSlip },
    { "progressPinWidth", &Tokens::progressPinWidth },
    { "progressPinHeight", &Tokens::progressPinHeight },
    { "progressPinGrow", &Tokens::progressPinGrow },
    { "progressPinGap", &Tokens::progressPinGap },
    { "timeLabelWidth", &Tokens::timeLabelWidth },
    { "ringThickness", &Tokens::ringThickness },
    { "stepDotSize", &Tokens::stepDotSize },
    { "stepDotGap", &Tokens::stepDotGap },
    { "largeButtonSize", &Tokens::largeButtonSize },
    { "largeButtonGlyphSize", &Tokens::largeButtonGlyphSize },
    { "collapseZoneHeight", &Tokens::collapseZoneHeight },
    { "collapseGlowHeight", &Tokens::collapseGlowHeight },
    { "collapseGlowOpacity", &Tokens::collapseGlowOpacity },
    { "collapseGlowSpread", &Tokens::collapseGlowSpread },
    { "stepShortWidth", &Tokens::stepShortWidth },
    { "stepLongWidth", &Tokens::stepLongWidth },
    { "stepHaloWidth", &Tokens::stepHaloWidth },
    { "stepHaloOpacity", &Tokens::stepHaloOpacity },
    { "badgeSize", &Tokens::badgeSize },
    { "badgeInset", &Tokens::badgeInset },
    { "swatchSize", &Tokens::swatchSize },
    { "switchSize", &Tokens::switchSize },
    { "switchKnobInset", &Tokens::switchKnobInset },
    { "tagHeight", &Tokens::tagHeight },
    { "tagPadding", &Tokens::tagPadding },
    { "hoverFadeDurationMs", &Tokens::hoverFadeDuration, true },
    { "artHoverGlyphSize", &Tokens::artHoverGlyphSize },
    { "marqueeSpeed", &Tokens::marqueeSpeed, true },
    { "marqueePauseMs", &Tokens::marqueePause },
    { "marqueeGap", &Tokens::marqueeGap },
    { "marqueeFadeWidth", &Tokens::marqueeFadeWidth },
    { "waveformBarCount", &Tokens::waveformBarCount, true },
    { "waveformBarWidth", &Tokens::waveformBarWidth },
    { "waveformBarGap", &Tokens::waveformBarGap },
    { "waveformPeriodMs", &Tokens::waveformPeriod },
    { "progressWavePeriodMs", &Tokens::progressWavePeriod },
    { "progressWaveSettleMs", &Tokens::progressWaveSettle },
    { "bubbleSize", &Tokens::bubbleSize, true },
    { "bubbleGap", &Tokens::bubbleGap },
    { "dragStartDistance", &Tokens::dragStartDistance },
    { "bridgeThickness", &Tokens::bridgeThickness },
    { "bridgeReach", &Tokens::bridgeReach },
    { "floatingGap", &Tokens::floatingGap },
    { "liftStartDistance", &Tokens::liftStartDistance },
    { "liftFollowDurationMs", &Tokens::liftFollowDuration, true },
    { "handleRevealDelayMs", &Tokens::handleRevealDelay, true },
    { "handleHideDelayMs", &Tokens::handleHideDelay, true },
    { "handleWidthDurationMs", &Tokens::handleWidthDuration, true },
    { "handleHeightDurationMs", &Tokens::handleHeightDuration, true },
    { "handleFillDurationMs", &Tokens::handleFillDuration, true },
    { "handleContentDelayMs", &Tokens::handleContentDelay, true },
    { "handleShadowBlur", &Tokens::handleShadowBlur },
    { "handleShadowOffset", &Tokens::handleShadowOffset },
    { "handleSize", &Tokens::handleSize },
    { "handleHoverSize", &Tokens::handleHoverSize },
    { "handleInset", &Tokens::handleInset },
    { "liftCatchDurationMs", &Tokens::liftCatchDuration, true },
    { "liftDetach", &Tokens::liftDetach },
    { "liftAttach", &Tokens::liftAttach },
    { "centreSnap", &Tokens::centreSnap },
    { "edgeSnap", &Tokens::edgeSnap },
    { "shadowBlur", &Tokens::shadowBlur, true },
    { "shadowOffset", &Tokens::shadowOffset },
    { "artShadowBlur", &Tokens::artShadowBlur },
    { "artGlowBlur", &Tokens::artGlowBlur },
    { "artShadowOffset", &Tokens::artShadowOffset },
    { "toastShadowBlur", &Tokens::toastShadowBlur },
    { "toastShadowOffset", &Tokens::toastShadowOffset },
    { "glassSnapOpacity", &Tokens::glassSnapOpacity },
    { "glassSnapInMs", &Tokens::glassSnapIn },
    { "glassSnapHoldMs", &Tokens::glassSnapHold },
    { "glassSnapOutMs", &Tokens::glassSnapOut },
    { "glassDenseOpacity", &Tokens::glassDenseOpacity, true }, // Transparency Low (decision 096)
    { "glassOpacity", &Tokens::glassOpacity },                 // ...Medium
    { "glassClearOpacity", &Tokens::glassClearOpacity },       // ...High
    { "glassDensePlainOpacity", &Tokens::glassDensePlainOpacity },
    { "glassPlainOpacity", &Tokens::glassPlainOpacity },
    { "glassClearPlainOpacity", &Tokens::glassClearPlainOpacity },
    { "glassGlowHeight", &Tokens::glassGlowHeight },
    { "glassGlowOpacity", &Tokens::glassGlowOpacity },
    { "glassGlowCurve", &Tokens::glassGlowCurve },
    { "glassCardGlowHeight", &Tokens::glassCardGlowHeight },
    { "glassCardGlowCurve", &Tokens::glassCardGlowCurve },
    { "glassGlowEdgeOpacity", &Tokens::glassGlowEdgeOpacity },
    { "glassRimWidth", &Tokens::glassRimWidth },
    { "glassLiquidDispersion", &Tokens::glassLiquidDispersion },
    { "glassLiquidControlOpacity", &Tokens::glassLiquidControlOpacity },
    { "glassLiquidBlur", &Tokens::glassLiquidBlur }, // liquid glass (decision 165)
    { "glassLiquidRim", &Tokens::glassLiquidRim },
    { "glassLiquidBend", &Tokens::glassLiquidBend },
    { "glassLiquidDim", &Tokens::glassLiquidDim },
    { "glassLiquidSaturation", &Tokens::glassLiquidSaturation },
    { "glassLiquidHighlightOpacity", &Tokens::glassLiquidHighlightOpacity },
    { "glassLiquidLipOpacity", &Tokens::glassLiquidLipOpacity },
    { "glassLiquidShineOpacity", &Tokens::glassLiquidShineOpacity },
    { "glassLiquidSurfaceShineOpacity", &Tokens::glassLiquidSurfaceShineOpacity },
    { "glassDarkenScale", &Tokens::glassDarkenScale },
    { "glassDarkenLift", &Tokens::glassDarkenLift },
    { "glassDenseLuminosity", &Tokens::glassDenseLuminosity },
    { "glassLuminosity", &Tokens::glassLuminosity },
    { "glassClearLuminosity", &Tokens::glassClearLuminosity },
    { "tabHeight", &Tokens::tabHeight, true },
    { "tabRowInset", &Tokens::tabRowInset },
    { "tabRowGap", &Tokens::tabRowGap },
    { "tabIconSize", &Tokens::tabIconSize },
    { "tabIconGap", &Tokens::tabIconGap },
    { "rowButtonWidth", &Tokens::rowButtonWidth },
    { "tabMutedOpacity", &Tokens::tabMutedOpacity },
    { "largeIconSize", &Tokens::largeIconSize },
    { "focusRingWidth", &Tokens::focusRingWidth },
    { "morphDurationMs", &Tokens::morphDuration, true },
    { "islandStyleDurationMs", &Tokens::islandStyleDuration, true },
    { "morphEase", &Tokens::morphEase },
    { "islandThemeDurationMs", &Tokens::islandThemeDuration },
    { "islandThemeEase", &Tokens::islandThemeEase },
    { "recolorEase", &Tokens::recolorEase }, // decision 171
    { "morphGrowShortestMs", &Tokens::morphGrowShortest },
    { "morphGrowReferenceMs", &Tokens::morphGrowReference },
    { "morphGrowMaxMs", &Tokens::morphGrowMax },
    { "morphGrowBounce", &Tokens::morphGrowBounce },
    { "morphShrinkShortestMs", &Tokens::morphShrinkShortest },
    { "morphShrinkReferenceMs", &Tokens::morphShrinkReference },
    { "morphShrinkMaxMs", &Tokens::morphShrinkMax },
    { "morphShrinkBounce", &Tokens::morphShrinkBounce },
    { "pillCompressionLimit", &Tokens::pillCompressionLimit },
    { "handleCompressionLimit", &Tokens::handleCompressionLimit },
    { "morphShrinkSettle", &Tokens::morphShrinkSettle },
    { "morphReferenceDistance", &Tokens::morphReferenceDistance },
    { "morphSpringSettle", &Tokens::morphSpringSettle },
    { "settleEase", &Tokens::settleEase },
    { "contentArriveScale", &Tokens::contentArriveScale },
    { "contentArriveDurationMs", &Tokens::contentArriveDuration },
    { "contentStaggerMs", &Tokens::contentStagger },
    { "contentStaggerRows", &Tokens::contentStaggerRows },
    { "alertPulseScale", &Tokens::alertPulseScale },
    { "alertPulseDurationMs", &Tokens::alertPulseDuration },
    { "flingMaxSpeed", &Tokens::flingMaxSpeed },
    { "flingStaleMs", &Tokens::flingStale },
    { "reducedMotionDurationMs", &Tokens::reducedMotionDuration },
    { "contentFadeDurationMs", &Tokens::contentFadeDuration },
    { "digitRollDurationMs", &Tokens::digitRollDuration },
    { "lyricDropDurationMs", &Tokens::lyricDropDuration },
    { "lyricLeadMs", &Tokens::lyricLead },
    { "followScrollDurationMs", &Tokens::followScrollDuration },
    { "lineHoverScale", &Tokens::lineHoverScale },
    { "noteHoverScale", &Tokens::noteHoverScale },
    { "lyricScrollHoldStart", &Tokens::lyricScrollHoldStart },
    { "lyricScrollHoldEnd", &Tokens::lyricScrollHoldEnd },
    { "lyricScrollLeastMs", &Tokens::lyricScrollLeast },
    { "coverResizeDurationMs", &Tokens::coverResizeDuration },
    { "openButtonDurationMs", &Tokens::openButtonDuration },
    { "collapseGlowDurationMs", &Tokens::collapseGlowDuration },
    { "contentRevealAt", &Tokens::contentRevealAt },
    { "recolorFastMs", &Tokens::recolorFast },
    { "recolorMediumMs", &Tokens::recolorMedium },
    { "recolorSlowMs", &Tokens::recolorSlow },
    { "pressScale", &Tokens::pressScale, true },
    { "pressDownDurationMs", &Tokens::pressDownDuration },
    { "pressDownEase", &Tokens::pressDownEase },
    { "pressReleaseDurationMs", &Tokens::pressReleaseDuration },
    { "pressReleaseEase", &Tokens::pressReleaseEase },
    { "alertDurationMs", &Tokens::alertDuration, true },
    { "toastDurationMs", &Tokens::toastDuration, true },
    { "toastNoteDurationMs", &Tokens::toastNoteDuration, true },
    { "toastSlideDurationMs", &Tokens::toastSlideDuration, true },
    { "menuOpenMs", &Tokens::menuOpenDuration },
    { "wheelWidth", &Tokens::wheelWidth },
    { "wheelRowHeight", &Tokens::wheelRowHeight },
    { "wheelBandHeight", &Tokens::wheelBandHeight },
    { "wheelRows", &Tokens::wheelRows },
    { "wheelPadding", &Tokens::wheelPadding },
    { "wheelRadius", &Tokens::wheelRadius },
    { "wheelGap", &Tokens::wheelGap },
    { "wheelOpenMs", &Tokens::wheelOpenDuration },
    { "wheelCloseMs", &Tokens::wheelCloseDuration },
    { "wheelScrollMs", &Tokens::wheelScrollDuration },
    { "stepFadeMs", &Tokens::stepFadeDuration },
    { "windowOpenGraceMs", &Tokens::windowOpenGrace },
    { "windowsPerProvider", &Tokens::windowsPerProvider },
    { "commandsPerProvider", &Tokens::commandsPerProvider },
    { "windowRevealLatestMs", &Tokens::windowRevealLatest },
    { "expandedIdleTimeoutMs", &Tokens::expandedIdleTimeout },
    { "heldAlertMaxAgeMs", &Tokens::heldAlertMaxAge },
    { "alertQueueCapacity", &Tokens::alertQueueCapacity },
    { "mediaSessionRecheckMs", &Tokens::mediaSessionRecheck },
    { "mediaSessionGoneGraceMs", &Tokens::mediaSessionGoneGrace },
    { "mediaSkipQuietMs", &Tokens::mediaSkipQuiet },
    { "volumeOpenDelayMs", &Tokens::volumeOpenDelay },
    { "lyricsDurationToleranceMs", &Tokens::lyricsDurationTolerance },
    { "lyricsRemembered", &Tokens::lyricsRemembered },
    { "mediaArtFadeMs", &Tokens::mediaArtFade },
    { "mediaArtRecheckMs", &Tokens::mediaArtRecheck },
    { "mediaReadStuckMs", &Tokens::mediaReadStuck },
    { "fullscreenRecheckMs", &Tokens::fullscreenRecheck },
    { "displaySettleMs", &Tokens::displaySettle },
    { "mediaReadRetries", &Tokens::mediaReadRetries },
    { "mediaArtRechecks", &Tokens::mediaArtRechecks },
    { "coverTintLingerMs", &Tokens::coverTintLinger, true },
    { "coverVividSaturation", &Tokens::coverVividSaturation },
    { "coverMinVivid", &Tokens::coverMinVivid },
    { "coverDarkIsland", &Tokens::coverDarkIsland },
    { "coverDarkAccent", &Tokens::coverDarkAccent },
    { "coverDarkInk", &Tokens::coverDarkInk },
    { "coverLightIsland", &Tokens::coverLightIsland },
    { "coverLightAccent", &Tokens::coverLightAccent },
    { "coverLightInk", &Tokens::coverLightInk },
    { "coverIslandChroma", &Tokens::coverIslandChroma },
    { "coverAccentChroma", &Tokens::coverAccentChroma },
    { "coverFullChroma", &Tokens::coverFullChroma },
    { "coverSecondShare", &Tokens::coverSecondShare },
    { "coverInkChroma", &Tokens::coverInkChroma },
    { "coverDarkGlow", &Tokens::coverDarkGlow },
    { "coverGlowLiftCusp", &Tokens::coverGlowLiftCusp },
    { "coverDarkGlowLifted", &Tokens::coverDarkGlowLifted },
    { "coverCardGlowLift", &Tokens::coverCardGlowLift },
    { "coverGlowEdgeLift", &Tokens::coverGlowEdgeLift },
    { "coverArtGlow", &Tokens::coverArtGlow },
    { "islandColor", &Tokens::islandColor, true },
    { "islandHighlightColor", &Tokens::islandHighlightColor },
    { "islandSecondColor", &Tokens::islandSecondColor }, // set from islandColor and the cover (live_tokens), not the file
    { "islandGlowColor", &Tokens::islandGlowColor },     // set from the cover as glass (decision 090), not the file
    { "islandCardGlowColor", &Tokens::islandCardGlowColor }, // ...an open card's, and its edge line (decision 166)
    { "islandGlowEdgeColor", &Tokens::islandGlowEdgeColor },
    { "artGlowColor", &Tokens::artGlowColor },           // the glow round a playing cover (decision 169)
    { "titleTextColor", &Tokens::titleTextColor },
    { "bodyTextColor", &Tokens::bodyTextColor },
    { "captionTextColor", &Tokens::captionTextColor },
    { "iconColor", &Tokens::iconColor },
    { "buttonColor", &Tokens::buttonColor },
    { "buttonOffColor", &Tokens::buttonOffColor },
    { "buttonDisabledColor", &Tokens::buttonDisabledColor },
    { "buttonHoverColor", &Tokens::buttonHoverColor },
    { "artHoverColor", &Tokens::artHoverColor },
    { "artHoverGlyphColor", &Tokens::artHoverGlyphColor },
    { "trackColor", &Tokens::trackColor },
    { "liveColor", &Tokens::liveColor },
    { "knobColor", &Tokens::knobColor },
    { "stepDoneColor", &Tokens::stepDoneColor },
    { "stepTodoColor", &Tokens::stepTodoColor },
    { "tabSelectedColor", &Tokens::tabSelectedColor },
    { "hoverColor", &Tokens::hoverColor },
    { "tileColor", &Tokens::tileColor },
    { "windowPaneColor", &Tokens::windowPaneColor },
    { "focusRingColor", &Tokens::focusRingColor },
    { "inputColor", &Tokens::inputColor },
    { "placeholderTextColor", &Tokens::placeholderTextColor },
    { "selectionColor", &Tokens::selectionColor },
    { "tagTextColor", &Tokens::tagTextColor },
    { "dangerColor", &Tokens::dangerColor },
    { "successColor", &Tokens::successColor },
    { "windowScrimColor", &Tokens::windowScrimColor },
    { "badgeColor", &Tokens::badgeColor },
    { "imagePlaceholderColor", &Tokens::imagePlaceholderColor },
    { "shadowColor", &Tokens::shadowColor },
    { "artShadowColor", &Tokens::artShadowColor },
    { "toastShadowColor", &Tokens::toastShadowColor },
    { "windowFloatDividerColor", &Tokens::windowFloatDividerColor },
    { "windowFloatEdgeColor", &Tokens::windowFloatEdgeColor },
    { "glassShadowColor", &Tokens::glassShadowColor },
    { "glassRimColor", &Tokens::glassRimColor },
    { "pickerOutlineColor", &Tokens::pickerOutlineColor },
    { "glassLuminosityColor", &Tokens::glassLuminosityColor },
    { "pomodoroFocusColor", &Tokens::pomodoroFocusColor },
    { "pomodoroBreakColor", &Tokens::pomodoroBreakColor },
    { "pomodoroFocusMs", &Tokens::pomodoroFocus, true },
    { "pomodoroBreakMs", &Tokens::pomodoroBreak },
    { "pomodoroFocusStepMs", &Tokens::pomodoroFocusStep },
    { "pomodoroFocusMaxMs", &Tokens::pomodoroFocusMax },
    { "pomodoroBreakStepMs", &Tokens::pomodoroBreakStep },
    { "pomodoroBreakMaxMs", &Tokens::pomodoroBreakMax },
    { "pomodoroLongBreakMs", &Tokens::pomodoroLongBreak },
    { "pomodoroRounds", &Tokens::pomodoroRounds },
    { "pomodoroFocusSkipsAllowed", &Tokens::pomodoroFocusSkipsAllowed },
    { "todoMaxLength", &Tokens::todoMaxLength },
    { "taskGroupNameMaxLength", &Tokens::taskGroupNameMaxLength },
    { "listVisibleRows", &Tokens::listVisibleRows },
    { "scrollStep", &Tokens::scrollStep },
    { "scrollDurationMs", &Tokens::scrollDuration },
    { "windowSidebarDurationMs", &Tokens::windowSidebarDuration },
    { "updateFirstCheckDelayMs", &Tokens::updateFirstCheckDelay, true },
    { "glassLiquidIntervalMs", &Tokens::glassLiquidInterval },
    { "updateCheckIntervalMs", &Tokens::updateCheckInterval },
    { "updateRetryMs", &Tokens::updateRetry },
    { "searchSetupDelayMs", &Tokens::searchSetupDelay, true },
    { "serviceUpdateRetryMs", &Tokens::serviceUpdateRetry },
    { "serviceUpdateRetryMaxMs", &Tokens::serviceUpdateRetryMax },
    { "serviceUpdateTries", &Tokens::serviceUpdateTries },
    { "doubleTapMs", &Tokens::doubleTap, true },
    { "doubleTapHoldMs", &Tokens::doubleTapHold, true },
    { "foregroundRetryMs", &Tokens::foregroundRetry, true },
    { "foregroundRetries", &Tokens::foregroundRetries },
    { "searchAppRows", &Tokens::searchAppRows, true },
    { "searchSettingRows", &Tokens::searchSettingRows },
    { "searchCommandRows", &Tokens::searchCommandRows },
    { "searchFileRows", &Tokens::searchFileRows },
    { "searchIconCache", &Tokens::searchIconCache },
    { "searchVisibleRows", &Tokens::searchVisibleRows },
    { "launcherRefreshMs", &Tokens::launcherRefresh },
    { "pickerCardRoom", &Tokens::pickerCardRoom, true }, // by a file dialog (decision 181)
    { "pickerFloatGap", &Tokens::pickerFloatGap },
    { "pickerPullMax", &Tokens::pickerPullMax },
    { "pickerLeanMs", &Tokens::pickerLean },
    { "pickerSettleMs", &Tokens::pickerSettle },
    { "pickerMoveMs", &Tokens::pickerMove },
    { "pickerMoveSnap", &Tokens::pickerMoveSnap },
    { "pickerFadeMs", &Tokens::pickerFade },
    { "pickerRecheckMs", &Tokens::pickerRecheck },
    { "pickerSendTimeoutMs", &Tokens::pickerSendTimeout },
};

const Field* findField(std::string_view name)
{
    for (const auto& f : kFields)
        if (name == f.name) return &f;
    return nullptr;
}

// --- Applying one value to one member, with shape and range checks ----------

// Returns a problem description, or empty if applied.
std::string apply(Tokens& t, const Field& field, const JsonValue& v)
{
    auto allNonNegative = [&] {
        for (float n : v.numbers) if (n < 0) return false;
        return true;
    };

    return std::visit([&](auto member) -> std::string {
        using T = std::remove_reference_t<decltype(t.*member)>;
        if constexpr (std::is_same_v<T, float>) {
            if (v.isArray) return "expected a number";
            if (!allNonNegative()) return "must not be negative";
            t.*member = v.numbers[0];
        } else if constexpr (std::is_same_v<T, Ms>) {
            if (v.isArray) return "expected a number of milliseconds";
            if (!allNonNegative()) return "must not be negative";
            t.*member = Ms{ std::lround(v.numbers[0]) };
        } else if constexpr (std::is_same_v<T, std::size_t>) {
            if (v.isArray || v.numbers[0] < 1 || v.numbers[0] != std::floor(v.numbers[0])) return "expected a whole number >= 1";
            t.*member = static_cast<std::size_t>(v.numbers[0]);
        } else if constexpr (std::is_same_v<T, Vec2>) {
            if (!v.isArray || v.numbers.size() != 2) return "expected [width, height]";
            if (!allNonNegative()) return "must not be negative";
            t.*member = { v.numbers[0], v.numbers[1] };
        } else if constexpr (std::is_same_v<T, Bezier>) {
            if (!v.isArray || v.numbers.size() != 4) return "expected [x1, y1, x2, y2]";
            if (v.numbers[0] < 0 || v.numbers[0] > 1 || v.numbers[2] < 0 || v.numbers[2] > 1) return "x1 and x2 must be within 0..1";
            t.*member = { { v.numbers[0], v.numbers[1] }, { v.numbers[2], v.numbers[3] } };
        } else if constexpr (std::is_same_v<T, Color>) {
            if (!v.isArray || (v.numbers.size() != 3 && v.numbers.size() != 4)) return "expected [r, g, b] or [r, g, b, alpha]";
            for (std::size_t i = 0; i < 3; ++i)
                if (v.numbers[i] < 0 || v.numbers[i] > 255 || v.numbers[i] != std::floor(v.numbers[i])) return "r, g, b must be whole numbers 0..255";
            float alpha = v.numbers.size() == 4 ? v.numbers[3] : 1.0f;
            if (alpha < 0 || alpha > 1) return "alpha must be within 0..1";
            auto channel = [](float n) { return static_cast<std::uint8_t>(n); };
            t.*member = { channel(v.numbers[0]), channel(v.numbers[1]), channel(v.numbers[2]),
                          static_cast<std::uint8_t>(std::lround(alpha * 255)) };
        }
        return "";
    }, field.member);
}

// [r, g, b], or [r, g, b, alpha] when it isn't opaque.
void writeColor(std::ostringstream& out, Color c)
{
    out << "[" << int(c.r) << ", " << int(c.g) << ", " << int(c.b);
    if (c.a != 255) out << ", " << c.a / 255.0;
    out << "]";
}

// "themes": { "Grape": { "islandColor": [24, 9, 42], ... }, ... } (decision 022).
// Each theme names only colour tokens: a theme recolours, it never resizes.
void readThemes(JsonReader& in, TokensParse& result)
{
    auto report = [&](int line, const std::string& where, const std::string& message) {
        result.problems.push_back("line " + std::to_string(line) + ": \"themes\" > " + where + ": " + message);
    };
    std::set<std::string> names;
    in.expect('{');
    while (!in.failed() && !in.peek('}')) {
        int line = in.line();
        Theme theme{ in.string() };
        if (theme.name.empty()) report(line, "\"\"", "a theme needs a name");
        else if (!names.insert(theme.name).second) report(line, "\"" + theme.name + "\"", "appears twice");
        in.expect(':');
        in.expect('{');
        std::set<std::string> seen;
        while (!in.failed() && !in.peek('}')) {
            int colorLine = in.line();
            std::string key = in.string();
            in.expect(':');
            JsonValue v = in.value();
            if (in.failed()) break;
            std::string where = "\"" + theme.name + "\" > \"" + key + "\"";
            const Field* field = findField(key);
            auto* color = field ? std::get_if<Color Tokens::*>(&field->member) : nullptr;
            Tokens scratch;
            if (!seen.insert(key).second) report(colorLine, where, "appears twice");
            else if (!color) report(colorLine, where, field ? "not a colour token" : "unknown token (typo?)");
            else if (std::string problem = apply(scratch, *field, v); !problem.empty()) report(colorLine, where, problem);
            else theme.colors.push_back({ key, scratch.**color });
            if (!in.peek(',')) break;
            in.expect(',');
        }
        in.expect('}');
        result.tokens.themes.push_back(std::move(theme));
        if (!in.peek(',')) break;
        in.expect(',');
    }
    in.expect('}');
}

} // namespace

TokensParse parseTokens(std::string_view json)
{
    TokensParse result;
    JsonReader in(json, result.problems);
    std::set<std::string> seen;

    in.expect('{');
    while (!in.failed() && !in.peek('}')) {
        int line = in.line();
        std::string key = in.string();
        in.expect(':');
        auto report = [&](const std::string& message) {
            result.problems.push_back("line " + std::to_string(line) + ": \"" + key + "\": " + message);
        };
        bool twice = !seen.insert(key).second;
        if (key == "themes") {
            readThemes(in, result);
            if (twice) report("appears twice");
        } else {
            JsonValue v = in.value();
            if (in.failed()) break;
            if (twice) report("appears twice");
            else if (const Field* field = findField(key)) {
                if (std::string problem = apply(result.tokens, *field, v); !problem.empty()) report(problem);
            } else report("unknown token (typo?)");
        }
        if (in.failed()) break;

        if (!in.peek(',')) break;
        in.expect(',');
    }
    in.expect('}');
    if (!in.failed() && !in.atEnd()) in.fail("unexpected text after the closing '}'");
    // What each theme looks like, for Settings' list: its island and accent,
    // and light or dark by that island (a theme that keeps the file's
    // islandColor is as light as the file). Perceived brightness, 0..255.
    for (Theme& theme : result.tokens.themes) {
        Tokens themed = withTheme(result.tokens, theme.name);
        theme.island = themed.islandColor;
        theme.accent = themed.liveColor;
        theme.light = pale(theme.island);
    }
    return result;
}

Tokens scaleTokens(const Tokens& t, float displayScale)
{
    float scale = displayScale * t.islandScale;
    // Factors, not lengths: a press squashes to 96% at any scale, and the size
    // knob isn't a size. Nor are font weights, text contrast or the cover's
    // lightnesses and chromas (decision 051), nor the shares below.
    auto unitless = [](const char* name) {
        std::string_view n(name);
        return n.starts_with("cover") || n == "progressPinGrow" || n == "pressScale" || n == "buttonPressScale" || n == "islandScale" || n == "textContrast" || n == "windowTextContrast" || n == "windowIconEmbolden" || n == "windowCheckboxStroke" || n == "listVisibleRows" || n == "listCardVisibleRows" || n == "searchVisibleRows" ||
               n == "primaryHoverOpacity" || n == "playGlyphNudge" || // a share of an opacity, of a width (decisions 066, 071)
               (n.starts_with("glass") && n.ends_with("Opacity")) || // opacities (decisions 089, 090, 096)
               n == "glassGlowCurve" || n == "glassCardGlowCurve" ||  // exponents (decisions 090, 166)
               n == "glassLiquidDispersion" || n == "glassLiquidDim" || n == "glassLiquidSaturation" || // shares (decision 165)
               n.starts_with("glassDarken") ||                        // a colour scale and lift (decision 100)
               (n.starts_with("glass") && n.ends_with("Luminosity")) || // shares of an opacity (decision 100)
               n.ends_with("Bounce") || n == "contentArriveScale" || n == "contentRevealAt" || n == "morphSpringSettle" || n == "morphShrinkSettle" || n == "pickerMoveSnap" || n == "alertPulseScale" || // shares (decision 080)
               n == "lineHoverScale" || n == "noteHoverScale" || // scales, not lengths
               n.starts_with("lyricScrollHold") || // shares of a line's time (decision 180)
               (n.size() > 10 && n.substr(n.size() - 10) == "FontWeight");
    };
    Tokens out = t;
    for (const Field& field : kFields) {
        if (unitless(field.name)) continue;
        if (auto* f = std::get_if<float Tokens::*>(&field.member)) out.**f *= scale;
        else if (auto* v = std::get_if<Vec2 Tokens::*>(&field.member)) out.**v = { (out.**v).x * scale, (out.**v).y * scale };
    }
    // XAML lays out Settings at the display scale regardless of island size.
    out.settingsWindowMinSize = { t.settingsWindowMinSize.x * displayScale, t.settingsWindowMinSize.y * displayScale };
    // Pointer travel should stay predictable when the user resizes the island.
    out.liftStartDistance = t.liftStartDistance * displayScale;
    out.liftAttach = t.liftAttach * displayScale;
    out.liftDetach = t.liftDetach * displayScale;
    return out;
}

Tokens withTheme(const Tokens& t, const std::string& name)
{
    for (const Theme& theme : t.themes)
        if (theme.name == name) return withColors(t, theme.colors);
    return t;
}

bool onlyColorsDiffer(const Tokens& a, const Tokens& b)
{
    Tokens mixed = b;
    mixed.fadeSpeed = a.fadeSpeed; // how fast colours fade isn't anything to rebuild either
    mixed.recolorFor = a.recolorFor;
    mixed.reducedMotion = a.reducedMotion; // read when a motion starts, like the fade speed
    mixed.glass = a.glass;                 // glass on or off only fades the fill (decision 089)
    mixed.glassTransparency = a.glassTransparency; // ...and so does how see-through it is (decision 096)
    mixed.glassStyle = a.glassStyle;       // ...and which glass: another picture under the same tint (decision 165)
    for (const Field& f : kFields)
        if (auto* member = std::get_if<Color Tokens::*>(&f.member)) mixed.*(*member) = a.*(*member);
    return mixed == a;
}

Tokens withColors(const Tokens& t, const std::vector<ThemeColor>& colors)
{
    Tokens out = t;
    for (const ThemeColor& c : colors) {
        const Field* field = findField(c.token);
        if (auto* color = field ? std::get_if<Color Tokens::*>(&field->member) : nullptr) out.**color = c.color;
    }
    return out;
}

std::string toJson(const Tokens& t)
{
    std::ostringstream out;
    out << "{\n";
    bool first = true;
    for (const auto& field : kFields) {
        if (!first) out << ",\n";
        if (!first && field.startsGroup) out << "\n";
        first = false;
        out << "  \"" << field.name << "\": ";
        std::visit([&](auto member) {
            const auto& v = t.*member;
            using T = std::remove_cvref_t<decltype(v)>;
            if constexpr (std::is_same_v<T, Vec2>) out << "[" << v.x << ", " << v.y << "]";
            else if constexpr (std::is_same_v<T, Bezier>) out << "[" << v.c1.x << ", " << v.c1.y << ", " << v.c2.x << ", " << v.c2.y << "]";
            else if constexpr (std::is_same_v<T, Ms>) out << v.count();
            else if constexpr (std::is_same_v<T, Color>) writeColor(out, v);
            else out << v;
        }, field.member);
    }
    out << ",\n\n  \"themes\": {";
    for (std::size_t i = 0; i < t.themes.size(); ++i) {
        const Theme& theme = t.themes[i];
        out << (i ? ",\n" : "\n") << "    \"" << theme.name << "\": {";
        for (std::size_t j = 0; j < theme.colors.size(); ++j) {
            out << (j ? ", " : " ") << "\"" << theme.colors[j].token << "\": ";
            writeColor(out, theme.colors[j].color);
        }
        out << (theme.colors.empty() ? "}" : " }");
    }
    out << (t.themes.empty() ? "}" : "\n  }") << "\n}\n";
    return out.str();
}

} // namespace cup
