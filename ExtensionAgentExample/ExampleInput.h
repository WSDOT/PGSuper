///////////////////////////////////////////////////////////////////////
// ExtensionAgentExample - Extension Agent Example Project for PGSuper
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

#include <EAF\EditableInput.h>
#include <EAF\Transaction.h>

/// @brief The data this extension adds to a project
struct ExampleData
{
   std::_tstring Answer = _T("User input"); // "My Command" asks for it
   bool bCheck = true;                      // the check box on the Edit Pier page

   bool operator==(const ExampleData&) const = default;
};

/// @brief The input of the example extension agent.
///
/// An extension that has data of its own keeps it in an object like this, and joins the edits of the project
/// (CExampleExtensionAgent::Init). It then gets the following without writing any code for it:
///  - its data is checked with the rules in Validate, whoever makes the change
///  - if an edit fails, its data is put back, together with the bridge
///  - Undo and Redo put back its data too
/// See \ref creating_an_extension_agent "Creating an Extension Agent".
class CExampleInput : public WBFL::EAF::EditableInput
{
public:
   WBFL::EAF::EditPart<ExampleData> Data{ *this };

protected:
   void Validate(WBFL::System::ValidationReport& report) const override
   {
      if (Data->Answer.empty()) report.AddError(_T("Example.Answer"), _T("Enter some text."));
   }
};

/// @brief What the OnOK of a property page returns: it changes the extension's data in the same Undo step as the dialog.
/// There is no Undo function: the project's Undo list remembers what the transaction changed in input that joined the edits.
class txnEditExample : public WBFL::EAF::Transaction
{
public:
   txnEditExample(CExampleInput& input, ExampleData data) : m_Input(input), m_Data(std::move(data)) {}

   void Execute() override
   {
      WBFL::EAF::EditScope edit(m_Input, Name());
      m_Input.Data.Edit() = m_Data;
      edit.Commit(); // if it isn't reached, the data is put back
   }

   std::unique_ptr<WBFL::EAF::Transaction> CreateClone() const override { return std::make_unique<txnEditExample>(m_Input, m_Data); }
   std::_tstring Name() const override { return _T("Edit Example Data"); }
   bool IsUndoable() const override { return true; }

private:
   CExampleInput& m_Input; // the agent has it. The Undo list is cleared when the agent leaves the edits
   ExampleData m_Data;
};
