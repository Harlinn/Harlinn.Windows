/*
   Copyright 2024-2026 Espen Harlinn

   Licensed under the Apache License, Version 2.0 (the "License");
   you may not use this file except in compliance with the License.
   You may obtain a copy of the License at

       http://www.apache.org/licenses/LICENSE-2.0

   Unless required by applicable law or agreed to in writing, software
   distributed under the License is distributed on an "AS IS" BASIS,
   WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
   See the License for the specific language governing permissions and
   limitations under the License.
*/

#include "pch.h"
#include <HWStdCtrls.h>

namespace Harlinn::Windows
{
    // --------------------------------------------------------------------
    // TextBox
    // --------------------------------------------------------------------
    TextBox::TextBox( ) = default;

    DWORD TextBox::GetStyle( ) const
    {
        DWORD style = Base::GetStyle( ) | ES_AUTOHSCROLL;
        if ( multiline_ )
        {
            style |= ES_MULTILINE | ES_AUTOVSCROLL;
        }
        if ( readOnly_ )
        {
            style |= ES_READONLY;
        }
        return style;
    }

    void TextBox::HandleMessage( Message& message )
    {
        Base::HandleMessage( message );
        if ( message.message == EM_SETLIMITTEXT && !message.handled )
        {
            maxLength_ = static_cast< unsigned int >( message.wParam );
        }
    }

    void TextBox::DoOnHandleCreated( )
    {
        SendMessage( EM_SETLIMITTEXT, maxLength_ );
        Base::DoOnHandleCreated( );
    }

    void TextBox::DoOnWindowSubClassed( )
    {
        Base::DoOnWindowSubClassed( );
        auto style = static_cast< DWORD >( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) );
        multiline_ = ( style & ES_MULTILINE ) != 0;
        readOnly_ = ( style & ES_READONLY ) != 0;
        maxLength_ = static_cast< unsigned int >( SendMessage( EM_GETLIMITTEXT ) );
    }

    void TextBox::DoOnBeforeRecreatingHandle( )
    {
        Base::DoOnBeforeRecreatingHandle( );
        readOnly_ = ReadOnly( );
    }

    void TextBox::DoOnCommand( Message& message )
    {
        Base::DoOnCommand( message );
        if ( message.message == REFLECTED_WM_COMMAND && HIWORD( message.wParam ) == EN_CHANGE )
        {
            OnTextChanged( this );
        }
    }

    bool TextBox::Multiline( ) const
    {
        return multiline_;
    }

    void TextBox::SetMultiline( bool value )
    {
        if ( multiline_ != value )
        {
            if ( IsSubClassed( ) )
            {
                throw std::logic_error( "Cannot change multiline mode on a subclassed edit" );
            }
            struct ModeRollback
            {
                TextBox& control;
                bool& mode;
                bool previous;
                bool committed = false;
                ~ModeRollback( ) noexcept
                {
                    if ( !committed )
                    {
                        if ( control.IsHandleCreated( ) )
                        {
                            mode = ( ::GetWindowLongPtrW( control.GetHandle( ), GWL_STYLE ) & ES_MULTILINE ) != 0;
                        }
                        else
                        {
                            mode = previous;
                        }
                    }
                }
            } rollback{ *this, multiline_, multiline_ };
            multiline_ = value;
            RecreateHandle( );
            rollback.committed = true;
        }
    }

    bool TextBox::ReadOnly( ) const
    {
        if ( IsHandleCreated( ) )
        {
            return ( ::GetWindowLongPtrW( GetHandle( ), GWL_STYLE ) & ES_READONLY ) != 0;
        }
        return readOnly_;
    }

    void TextBox::SetReadOnly( bool value )
    {
        if ( IsHandleCreated( ) && !SendMessage( EM_SETREADONLY, value ? TRUE : FALSE ) )
        {
            throw std::runtime_error( "Unable to set edit control read-only state" );
        }
        readOnly_ = value;
    }

    unsigned int TextBox::MaxLength( ) const
    {
        return maxLength_;
    }

    void TextBox::SetMaxLength( unsigned int value )
    {
        maxLength_ = value;
        if ( IsHandleCreated( ) )
        {
            SendMessage( EM_SETLIMITTEXT, value );
        }
    }

    TextBox& TextBox::SetTextLimit( UINT value )
    {
        SetMaxLength( value );
        return *this;
    }
}