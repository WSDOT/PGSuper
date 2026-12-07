///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#pragma once

#include "BridgeModelViewController.h"
#include "BridgeModelViewChildFrame.h"

class CBridgeModelViewController : public IBridgeModelViewController
{
public:
   CBridgeModelViewController();
   virtual ~CBridgeModelViewController();

   void Init(CBridgeModelViewChildFrame* pFrame,const std::shared_ptr<IEAFViewController>& pStandardController);


// IEAFViewController
public:
   virtual bool IsOpen() const override;

   // Closes the view
   virtual void Close() override;

   // implement later....
   //virtual void Move(INT x, INT y) = 0;
   //virtual void Size(INT x, INT y) = 0;
   //virtual void GetSize() = 0;
   //virtual void GetPosition() = 0;
   //virtual void GetState() = 0;
   virtual void Minimize() override;
   virtual void Maximize() override;
   virtual void Restore() override;

// IBridgeModelViewController
public:
   // Other methods... Print(bUseDefault/bPrompt), SelectGirder, SelectDeck, SelectAlignment, SelectRailingSystem, Delete, Insert....
   // Set the top/bottom split screen fraction (50/50, 60/40...)
   virtual void GetGroupRange(GroupIndexType* pStartGroupIdx,GroupIndexType* pEndGroupIdx) const override;
   virtual void SetGroupRange(GroupIndexType startGroupIdx,GroupIndexType endGroupIdx) override;
   virtual Float64 GetCutStation() const override;
   virtual void SetCutStation(Float64 station) override;
   virtual void SetViewMode(IBridgeModelViewController::ViewMode mode) override;
   virtual IBridgeModelViewController::ViewMode GetViewMode() const override;
   virtual void NorthUp(bool bNorthUp) override;
   virtual bool NorthUp() const override;
   virtual void ShowLabels(bool bShowLabels) override;
   virtual bool ShowLabels() const override;
   virtual void ShowDimensions(bool bShowDimensions) override;
   virtual bool ShowDimensions() const override;
   virtual void ShowBridge(bool bShowBridge) override;
   virtual bool ShowBridge() const override;
   virtual void Schematic(bool bSchematic) override;
   virtual bool Schematic() const override;

private:
   CBridgeModelViewChildFrame* m_pFrame;
   std::shared_ptr<IEAFViewController> m_pStdController;
};

