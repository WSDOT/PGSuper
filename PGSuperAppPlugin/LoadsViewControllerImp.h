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

#include "LoadsViewController.h"
#include "EditLoadsChildFrm.h"
#include "EditLoadsView.h"

class CLoadsViewController : public ILoadsViewController
{
public:
   CLoadsViewController();
   virtual ~CLoadsViewController();

   void Init(CEditLoadsChildFrame* pFrame, const std::shared_ptr<IEAFViewController>& pStandardController);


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

   // ILoadsViewController
public:
   virtual void SortBy(Field field,Direction direction) override;
   virtual IndexType GetLoadCount() const override;
   virtual std::_tstring GetFieldValue(IndexType idx, Field field) const override;
   virtual void DeleteLoad(IndexType idx) override;

private:
   CEditLoadsChildFrame* m_pFrame;
   CEditLoadsView* m_pView;
   std::shared_ptr<IEAFViewController> m_pStdController;
};

