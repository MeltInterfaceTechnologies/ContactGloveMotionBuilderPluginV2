#pragma once

#include "ContactGloveDevice.h"

#include <array>
#include <string>
#include <vector>

class ContactGloveV2Layout : public FBDeviceLayout
{
    FBDeviceLayoutDeclare(ContactGloveV2Layout, FBDeviceLayout);

public:
    bool FBCreate() override;
    void FBDestroy() override;

private:
    struct HandControls {
        FBLabel label;
        FBList gloveList;
        FBLabel status;
        FBLabel profile;
        // Glove id of each gloveList item; "" is the automatic selection.
        std::vector<std::string> itemIds;
    };

    void UICreate();
    void UICreateMainLayout();
    void UICreateHandRow(cgmb::HandSide side, const char* attachTo);
    void UICreateLicenseLayout();
    void UIConfigure();
    void UIRefreshHands();
    void UIRefreshGloveList(cgmb::HandSide side, const std::vector<cgmb::GloveInfo>& gloves);
    void UIRefreshConnectionControls();

    void EventTabPanelChange(HISender pSender, HKEvent pEvent);
    void EventHostChange(HISender pSender, HKEvent pEvent);
    void EventLeftGloveChange(HISender pSender, HKEvent pEvent);
    void EventRightGloveChange(HISender pSender, HKEvent pEvent);
    void EventDeviceStatusChange(HISender pSender, HKEvent pEvent);
    void EventIdle(HISender pSender, HKEvent pEvent);

    void ApplyGloveSelection(cgmb::HandSide side);
    HandControls& Hand(cgmb::HandSide side);

    ContactGloveV2Device* device = nullptr;

    FBTabPanel tabPanel;
    FBLayout mainLayout;
    FBLayout licenseLayout;

    FBLabel labelHost;
    FBEdit editHost;
    FBLabel labelPort;
    FBEditNumber editPort;
    FBLabel labelReceivePort;
    FBEditNumber editReceivePort;
    FBLabel labelSkeletonSource;
    FBList listSkeletonSource;
    std::array<HandControls, 2> hands;
    FBLabel labelNote;

    FBScrollBox scrollBoxLicense;
    FBLabel labelLicense;

    static constexpr int kSpace = 4;
    static constexpr int kTabHeight = 25;
    static constexpr int kLabelWidth = 120;
    static constexpr int kRowHeight = 18;
    static constexpr int kEditWidth = 160;
    static constexpr int kStatusWidth = 360;
    static constexpr int kNoteWidth = 640;
    static constexpr int kNoteHeight = 36;
    static constexpr int kLicenseWidth = 520;
    static constexpr int kLicenseHeight = 520;
};
