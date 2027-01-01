// AboutDialog.xaml.h
//
// Copyright (C) 2025, Celestia Development Team
//
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.

#pragma once

#include "AboutDialog.g.h"

namespace winrt::CelestiaWinUI::implementation
{
    struct AboutDialog : AboutDialogT<AboutDialog>
    {
        AboutDialog();
        void InitializeComponent();
        void Version_Click(Windows::Foundation::IInspectable const&, Microsoft::UI::Xaml::RoutedEventArgs const&);

    private:
        int versionClicks{};
    };
}

namespace winrt::CelestiaWinUI::factory_implementation
{
    struct AboutDialog : AboutDialogT<AboutDialog, implementation::AboutDialog>
    {
    };
}
