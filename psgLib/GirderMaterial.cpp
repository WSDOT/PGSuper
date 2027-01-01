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

#include "StdAfx.h"
#include <PsgLib\GirderMaterial.h>
#include <Units\Convert.h>
#include <StdIo.h>

#include <LRFD\StrandPool.h>
#include <Materials/SimpleConcrete.h>

/****************************************************************************
CLASS
   CGirderMaterial
****************************************************************************/



////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
CGirderMaterial::CGirderMaterial()
{
}  

CGirderMaterial::~CGirderMaterial()
{
}

bool CGirderMaterial::operator==(const CGirderMaterial& rOther) const
{
   if ( Concrete != rOther.Concrete )
   {
      return false;
   }

   return true;
}

bool CGirderMaterial::operator!=(const CGirderMaterial& rOther) const
{
   return !operator==(rOther);
}

void CGirderMaterial::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   Concrete.Save(pStrSave,pProgress);
}

void CGirderMaterial::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   Concrete.Load(pStrLoad,pProgress);
}
