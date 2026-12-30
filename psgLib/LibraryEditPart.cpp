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


#include "stdafx.h"
#include <PsgLib\LibraryEditPart.h>
#include <algorithm>

CLibraryEditPart::CLibraryEditPart(WBFL::EAF::EditableInput& owner, psgLibraryManager* const& pLibraries, Restored restored) :
   EditPartBase(owner), m_pLibraries(pLibraries), m_Restored(std::move(restored))
{
}

bool CLibraryEditPart::IsChanged() const
{
   if (!m_Before)
   {
      return false;
   }

   const auto& before = *static_cast<const Contents*>(m_Before.get());
   const auto now = m_pLibraries->GetContents();
   return !std::equal(before.begin(), before.end(), now.begin(), now.end(), [](const auto& a, const auto& b) { return a->IsSame(*b); });
}

void CLibraryEditPart::BeginEdit()
{
   m_RolledBack.clear();
   if (m_pLibraries)
   {
      m_Before = std::make_shared<Contents>(m_pLibraries->GetContents());
   }
}

std::shared_ptr<void> CLibraryEditPart::GetAfter() const
{
   return std::make_shared<Contents>(m_pLibraries->GetContents());
}

void CLibraryEditPart::Put(const std::shared_ptr<void>& value)
{
   RequireEdit();
   PutBack(*static_cast<const Contents*>(value.get()), false);
}

void CLibraryEditPart::Rollback() noexcept
{
   if (IsChanged())
   {
      m_RolledBack = m_pLibraries->GetContents();
      PutBack(*static_cast<const Contents*>(m_Before.get()), true);
   }
   m_Before.reset();
}

void CLibraryEditPart::PutBack(const Contents& contents, bool bIsRollback)
{
   const auto entries = m_pLibraries->SetContents(contents);
   if (m_Restored)
   {
      m_Restored(entries, bIsRollback);
   }
}
