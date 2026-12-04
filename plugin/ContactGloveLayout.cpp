#include "ContactGloveLayout.h"

#include <algorithm>

using cgmb::HandSide;

FBDeviceLayoutImplementation(ContactGloveV2Layout);
FBRegisterDeviceLayout(ContactGloveV2Layout,
    CGMB_DEVICE_CLASSSTR,
    CgmbResourcePath(CGMB_ICON_FILENAME).string().c_str());

namespace {

const char* kLicenseText =
    R"(This plugin includes the ContactGlove C++ SDK v2. Its license and third-party notices are
installed in plugins/ContactGloveMotionBuilderV2/licenses/ContactGloveSDKv2.

oscpack -- Open Sound Control (OSC) packet manipulation library
http://www.rossbencina.com/code/oscpack

Copyright (c) 2004-2013 Ross Bencina <rossb@audiomulch.com>

Permission is hereby granted, free of charge, to any person obtaining
a copy of this software and associated documentation files
(the "Software"), to deal in the Software without restriction,
including without limitation the rights to use, copy, modify, merge,
publish, distribute, sublicense, and/or sell copies of the Software,
and to permit persons to whom the Software is furnished to do so,
subject to the following conditions:

The above copyright notice and this permission notice shall be
included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.
IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

###

The text above constitutes the entire oscpack license; however,
the oscpack developer(s) also make the following non-binding requests:

Any person wishing to distribute modifications to the Software is
requested to send the modifications to the original developer so that
they can be incorporated into the canonical version. It is also
requested that these non-binding requests be included whenever the
above license is reproduced.)";

std::string GloveLabel(const cgmb::GloveInfo& glove)
{
    if (glove.name.empty()) return glove.id;
    return glove.name + " (" + glove.id + ")";
}

} // namespace

bool ContactGloveV2Layout::FBCreate()
{
    device = static_cast<ContactGloveV2Device*>(static_cast<FBDevice*>(Device));

    UICreate();
    UIConfigure();

    device->OnStatusChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventDeviceStatusChange);
    OnIdle.Add(this, (FBCallback)&ContactGloveV2Layout::EventIdle);
    return true;
}

void ContactGloveV2Layout::FBDestroy()
{
    OnIdle.Remove(this, (FBCallback)&ContactGloveV2Layout::EventIdle);
    device->OnStatusChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventDeviceStatusChange);
    tabPanel.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventTabPanelChange);
    editHost.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);
    editPort.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);
    editReceivePort.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);
    listSkeletonSource.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);
    Hand(HandSide::Left).gloveList.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventLeftGloveChange);
    Hand(HandSide::Right).gloveList.OnChange.Remove(this, (FBCallback)&ContactGloveV2Layout::EventRightGloveChange);
}

ContactGloveV2Layout::HandControls& ContactGloveV2Layout::Hand(HandSide side)
{
    return hands[side == HandSide::Left ? 0 : 1];
}

void ContactGloveV2Layout::UICreate()
{
    AddRegion("TabPanel", "TabPanel",
        0, kFBAttachLeft, "", 1.00,
        0, kFBAttachTop, "", 1.00,
        0, kFBAttachRight, "", 1.00,
        kTabHeight, kFBAttachNone, NULL, 1.00);
    AddRegion("MainLayout", "MainLayout",
        kSpace, kFBAttachLeft, "TabPanel", 1.00,
        kSpace, kFBAttachBottom, "TabPanel", 1.00,
        -kSpace, kFBAttachRight, "TabPanel", 1.00,
        -kSpace, kFBAttachBottom, "", 1.00);

    SetControl("TabPanel", tabPanel);
    SetControl("MainLayout", mainLayout);

    UICreateMainLayout();
    UICreateLicenseLayout();
}

void ContactGloveV2Layout::UICreateMainLayout()
{
    struct Row {
        const char* labelRegion;
        const char* editRegion;
        const char* attachTo;
        FBLabel* label;
        FBVisualComponent* edit;
    };
    const Row rows[] = {
        {"LabelHost", "EditHost", "", &labelHost, &editHost},
        {"LabelPort", "EditPort", "LabelHost", &labelPort, &editPort},
        {"LabelReceivePort", "EditReceivePort", "LabelPort", &labelReceivePort, &editReceivePort},
        {"LabelSkeletonSource", "SkeletonSource", "LabelReceivePort", &labelSkeletonSource, &listSkeletonSource},
    };
    for (const auto& row : rows)
    {
        mainLayout.AddRegion(row.labelRegion, row.labelRegion,
            kSpace, kFBAttachLeft, "", 1.00,
            kSpace, *row.attachTo ? kFBAttachBottom : kFBAttachTop, row.attachTo, 1.00,
            kLabelWidth, kFBAttachNone, NULL, 1.00,
            kRowHeight, kFBAttachNone, NULL, 1.00);
        mainLayout.SetControl(row.labelRegion, *row.label);
        mainLayout.AddRegion(row.editRegion, row.editRegion,
            kSpace, kFBAttachRight, row.labelRegion, 1.00,
            0, kFBAttachTop, row.labelRegion, 1.00,
            kEditWidth, kFBAttachNone, NULL, 1.00,
            0, kFBAttachHeight, row.labelRegion, 1.00);
        mainLayout.SetControl(row.editRegion, *row.edit);
    }

    UICreateHandRow(HandSide::Left, "LabelSkeletonSource");
    UICreateHandRow(HandSide::Right, "ProfileLeft");

    mainLayout.AddRegion("Note", "Note",
        kSpace, kFBAttachLeft, "", 1.00,
        kSpace * 2, kFBAttachBottom, "ProfileRight", 1.00,
        kNoteWidth, kFBAttachNone, NULL, 1.00,
        kNoteHeight, kFBAttachNone, NULL, 1.00);
    mainLayout.SetControl("Note", labelNote);
}

void ContactGloveV2Layout::UICreateHandRow(HandSide side, const char* attachTo)
{
    auto& hand = Hand(side);
    const std::string name = cgmb::HandSideName(side);
    const std::string labelRegion = "Label" + name;
    const std::string listRegion = "Glove" + name;
    const std::string statusRegion = "Status" + name;
    const std::string profileRegion = "Profile" + name;

    mainLayout.AddRegion(labelRegion.c_str(), labelRegion.c_str(),
        kSpace, kFBAttachLeft, "", 1.00,
        kSpace * 3, kFBAttachBottom, attachTo, 1.00,
        kLabelWidth, kFBAttachNone, NULL, 1.00,
        kRowHeight, kFBAttachNone, NULL, 1.00);
    mainLayout.SetControl(labelRegion.c_str(), hand.label);

    mainLayout.AddRegion(listRegion.c_str(), listRegion.c_str(),
        kSpace, kFBAttachRight, labelRegion.c_str(), 1.00,
        0, kFBAttachTop, labelRegion.c_str(), 1.00,
        kStatusWidth, kFBAttachNone, NULL, 1.00,
        0, kFBAttachHeight, labelRegion.c_str(), 1.00);
    mainLayout.SetControl(listRegion.c_str(), hand.gloveList);

    mainLayout.AddRegion(statusRegion.c_str(), statusRegion.c_str(),
        0, kFBAttachLeft, listRegion.c_str(), 1.00,
        kSpace, kFBAttachBottom, listRegion.c_str(), 1.00,
        kStatusWidth, kFBAttachNone, NULL, 1.00,
        kRowHeight, kFBAttachNone, NULL, 1.00);
    mainLayout.SetControl(statusRegion.c_str(), hand.status);

    mainLayout.AddRegion(profileRegion.c_str(), profileRegion.c_str(),
        0, kFBAttachLeft, statusRegion.c_str(), 1.00,
        0, kFBAttachBottom, statusRegion.c_str(), 1.00,
        kNoteWidth, kFBAttachNone, NULL, 1.00,
        kRowHeight, kFBAttachNone, NULL, 1.00);
    mainLayout.SetControl(profileRegion.c_str(), hand.profile);
}

void ContactGloveV2Layout::UICreateLicenseLayout()
{
    licenseLayout.AddRegion("ScrollBoxLicense", "ScrollBoxLicense",
        kSpace, kFBAttachLeft, "", 1.00,
        kSpace, kFBAttachTop, "", 1.00,
        -kSpace, kFBAttachRight, "", 1.00,
        -kSpace, kFBAttachBottom, "", 1.00);
    licenseLayout.SetControl("ScrollBoxLicense", scrollBoxLicense);

    auto* content = scrollBoxLicense.GetContent();
    content->AddRegion("LabelLicense", "LabelLicense",
        0, kFBAttachLeft, "ScrollBoxLicense", 1.00,
        0, kFBAttachTop, "ScrollBoxLicense", 1.00,
        0, kFBAttachRight, "ScrollBoxLicense", 1.00,
        kLicenseHeight, kFBAttachNone, NULL, 1.00);
    content->SetControl("LabelLicense", labelLicense);
}

void ContactGloveV2Layout::UIConfigure()
{
    tabPanel.Items.SetString("General~License");
    tabPanel.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventTabPanelChange);

    const auto host = device->GetHostSettings();
    labelHost.Caption = "DivingStation IP :";
    editHost.Text = host.ipAddress.c_str();
    editHost.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);

    labelPort.Caption = "DivingStation port :";
    editPort.Min = 1;
    editPort.Max = 65535;
    editPort.Precision = 0;
    editPort.Value = static_cast<double>(host.port);
    editPort.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);

    labelReceivePort.Caption = "Receive port :";
    editReceivePort.Min = 1;
    editReceivePort.Max = 65535;
    editReceivePort.Precision = 0;
    editReceivePort.Value = static_cast<double>(host.receivePort);
    editReceivePort.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);

    labelSkeletonSource.Caption = "Skeleton source :";
    listSkeletonSource.Style = kFBDropDownList;
    listSkeletonSource.Items.Add("Retargeted");
    listSkeletonSource.Items.Add("Raw (before retargeting)");
    listSkeletonSource.ItemIndex = host.skeletonSource == cgmb::SkeletonSource::Raw ? 1 : 0;
    listSkeletonSource.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventHostChange);

    Hand(HandSide::Left).label.Caption = "Left glove :";
    Hand(HandSide::Right).label.Caption = "Right glove :";
    for (auto side : {HandSide::Left, HandSide::Right})
    {
        auto& hand = Hand(side);
        hand.gloveList.Style = kFBDropDownList;
        hand.status.Caption = "";
    }
    Hand(HandSide::Left).gloveList.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventLeftGloveChange);
    Hand(HandSide::Right).gloveList.OnChange.Add(this, (FBCallback)&ContactGloveV2Layout::EventRightGloveChange);

    labelNote.Caption =
        "ContactGlove3 Pro does not provide wrist rotation. Place the Wrist models with your own tracker or rig.";

    labelLicense.Caption = kLicenseText;
    scrollBoxLicense.SetContentWidth(kLicenseWidth);
    scrollBoxLicense.SetContentHeight(kLicenseHeight);

    UIRefreshHands();
    UIRefreshConnectionControls();
}

void ContactGloveV2Layout::UIRefreshConnectionControls()
{
    const bool editable = !device->Online;
    editHost.Enabled = editable;
    editPort.Enabled = editable;
    editReceivePort.Enabled = editable;
    listSkeletonSource.Enabled = editable;
}

void ContactGloveV2Layout::UIRefreshHands()
{
    const auto gloves = device->ListGloves();
    for (auto side : {HandSide::Left, HandSide::Right})
    {
        UIRefreshGloveList(side, gloves);

        const auto slot = device->GetHandStatus(side);
        std::string text = cgmb::HandStatusText(slot.status);
        if (!slot.glove.id.empty())
        {
            text += " - " + GloveLabel(slot.glove);
            if (slot.glove.batteryPercentage >= 0)
            {
                text += " " + std::to_string(slot.glove.batteryPercentage) + "%";
            }
        }
        Hand(side).status.Caption = text.c_str();
        std::string profile = !device->Online || slot.profileUuid.empty() ? "" :
            "Profile: " + (slot.profileName.empty() ? slot.profileUuid : slot.profileName);
        std::replace_if(profile.begin(), profile.end(),
                        [](unsigned char c) { return c < 0x20 || c == 0x7f; }, ' ');
        Hand(side).profile.Caption = profile.c_str();
    }
}

void ContactGloveV2Layout::UIRefreshGloveList(HandSide side, const std::vector<cgmb::GloveInfo>& gloves)
{
    auto& hand = Hand(side);
    const std::string requested = device->GetRequestedGlove(side);

    std::vector<std::string> ids = {""};
    std::vector<std::string> labels = {"Auto"};
    bool requestedListed = requested.empty();
    for (const auto& glove : cgmb::GlovesForSide(gloves, side))
    {
        ids.push_back(glove.id);
        labels.push_back(GloveLabel(glove));
        requestedListed = requestedListed || glove.id == requested;
    }
    if (!requestedListed)
    {
        // Keep an assignment loaded from a scene even while that glove is offline.
        ids.push_back(requested);
        labels.push_back(requested + " (not found)");
    }

    if (ids == hand.itemIds) return;

    hand.itemIds = ids;
    hand.gloveList.Items.Clear();
    int selected = 0;
    for (std::size_t i = 0; i < ids.size(); ++i)
    {
        hand.gloveList.Items.Add(labels[i].c_str());
        if (ids[i] == requested) selected = static_cast<int>(i);
    }
    hand.gloveList.ItemIndex = selected;
}

void ContactGloveV2Layout::ApplyGloveSelection(HandSide side)
{
    auto& hand = Hand(side);
    const int index = hand.gloveList.ItemIndex;
    if (index < 0 || static_cast<std::size_t>(index) >= hand.itemIds.size()) return;
    device->SetRequestedGlove(side, hand.itemIds[static_cast<std::size_t>(index)]);
}

void ContactGloveV2Layout::EventTabPanelChange(HISender, HKEvent)
{
    switch (tabPanel.ItemIndex)
    {
    case 0:
        SetControl("MainLayout", mainLayout);
        break;
    case 1:
        SetControl("MainLayout", licenseLayout);
        break;
    }
}

void ContactGloveV2Layout::EventHostChange(HISender, HKEvent)
{
    cgmb::HostSettings host;
    host.ipAddress = editHost.Text.AsString();
    host.port = static_cast<uint32_t>(editPort.Value);
    host.receivePort = static_cast<uint32_t>(editReceivePort.Value);
    host.skeletonSource = listSkeletonSource.ItemIndex == 1 ? cgmb::SkeletonSource::Raw
                                                          : cgmb::SkeletonSource::Retargeted;
    device->SetHostSettings(host);
}

void ContactGloveV2Layout::EventLeftGloveChange(HISender, HKEvent)
{
    ApplyGloveSelection(HandSide::Left);
}

void ContactGloveV2Layout::EventRightGloveChange(HISender, HKEvent)
{
    ApplyGloveSelection(HandSide::Right);
}

void ContactGloveV2Layout::EventDeviceStatusChange(HISender, HKEvent)
{
    UIRefreshConnectionControls();
}

void ContactGloveV2Layout::EventIdle(HISender, HKEvent)
{
    UIRefreshHands();
}
