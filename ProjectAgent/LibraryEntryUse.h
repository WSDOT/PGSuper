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

#include "LibraryEntryObserver.h"

// A library entry counts its uses, and tells its users when it is edited. An entry that is used can't be deleted.

/// Gets the entry named key, and uses it. *ppEntry is nullptr if the library doesn't have it.
template <class EntryType, class LibType>
void use_library_entry( pgsLibraryEntryObserver* pObserver, LPCTSTR lpcstrKey, EntryType** ppEntry, LibType& prjLib)
{
   // First check and see if it is already in the project library
   const EntryType* pProjectEntry = prjLib.LookupEntry( lpcstrKey );

   *ppEntry = pProjectEntry; // Reference count has been added.
   if ( *ppEntry )
   {
      (*ppEntry)->Attach( *pObserver );
   }
}

template <class EntryType, class LibType>
void use_library_entry(pgsLibraryEntryObserver* pObserver, const std::_tstring& key, EntryType** ppEntry, LibType& prjLib)
{
   use_library_entry<EntryType, LibType>(pObserver, key.c_str(), ppEntry, prjLib);
}

/// Ends the use of an entry. Does nothing if pEntry is nullptr. The caller must not use its pointer again.
template <class EntryType,class LibType>
void release_library_entry( pgsLibraryEntryObserver* pObserver, EntryType* pEntry, LibType& prjLib)
{
   if ( pEntry == nullptr )
   {
      return;
   }

   // Release from the project library
   pEntry->Detach( *pObserver );

   // Release it because we are no longer using it for input data
   pEntry->Release();
}
