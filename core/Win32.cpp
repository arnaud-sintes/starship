#include "Win32.h"

#define NOMINMAX // keep std::min/max usable
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#undef GetModuleHandle

#pragma comment( lib, "winhttp.lib" )
#pragma comment( lib, "shell32.lib" )


// ----------------

void Win32::ShowConsole( const bool _show )
{
    _ShowWindow( { ::GetConsoleWindow(), false }, _show );
}


std::optional< std::string > Win32::HttpsGet( const std::wstring & _host, const std::wstring & _path, const std::wstring & _userAgent )
{
    struct Internet
    {
        ::HINTERNET handle;
        ~Internet() { if( handle ) ::WinHttpCloseHandle( handle ); }
    };
    const Internet session{ ::WinHttpOpen( _userAgent.c_str(), WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0 ) };
    if( !session.handle )
        return std::nullopt;
    ::WinHttpSetTimeouts( session.handle, 4000, 4000, 4000, 6000 ); // resolve, connect, send, receive
    const Internet connection{ ::WinHttpConnect( session.handle, _host.c_str(), INTERNET_DEFAULT_HTTPS_PORT, 0 ) };
    if( !connection.handle )
        return std::nullopt;
    const Internet request{ ::WinHttpOpenRequest( connection.handle, L"GET", _path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE ) };
    if( !request.handle
        || !::WinHttpSendRequest( request.handle, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0 )
        || !::WinHttpReceiveResponse( request.handle, nullptr ) )
        return std::nullopt;
    ::DWORD status{ 0 }, size{ sizeof( status ) };
    if( !::WinHttpQueryHeaders( request.handle, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX ) || status != 200 )
        return std::nullopt;
    constexpr size_t maxSize{ 256 * 1024 };
    std::string body;
    for( ::DWORD available{ 0 }; ::WinHttpQueryDataAvailable( request.handle, &available ) && available > 0 && body.size() < maxSize; ) {
        std::string chunk( available, ' ' );
        ::DWORD read{ 0 };
        if( !::WinHttpReadData( request.handle, chunk.data(), available, &read ) )
            return std::nullopt;
        body.append( chunk, 0, read );
    }
    return body;
}


void Win32::OpenUrl( const std::string & _url )
{
    if( !_url.starts_with( "https://" ) ) // only web pages
        return;
    ::ShellExecuteW( nullptr, L"open", std::wstring{ _url.begin(), _url.end() }.c_str(), nullptr, nullptr, SW_SHOWNORMAL );
}


void Win32::ShowError( const std::string & _message )
{
    ::MessageBoxW( nullptr, std::wstring{ _message.begin(), _message.end() }.c_str(), L"Starship", MB_OK | MB_ICONERROR | MB_SETFOREGROUND );
}


void Win32::SetProcessRealtimePriority()
{
    ::SetPriorityClass( ::GetCurrentProcess(), REALTIME_PRIORITY_CLASS );
}


void Win32::SetThreadRealtimePriority( const bool _realtime )
{
    ::SetThreadPriority( ::GetCurrentThread(), _realtime ? THREAD_PRIORITY_TIME_CRITICAL : THREAD_PRIORITY_NORMAL );
}


std::optional< std::string > Win32::GetTemporaryFolder()
{
	char lpTempPathBuffer[ MAX_PATH ];
    ::DWORD dwRetVal{ ::GetTempPathA( MAX_PATH, lpTempPathBuffer ) };
	if( dwRetVal >= MAX_PATH || dwRetVal == 0 )
		return {};
    return std::string{ lpTempPathBuffer };
}


void Win32::SetDpiAware()
{
    // per-monitor v2 when available (Windows 10 1703+), system-aware otherwise:
    using FnSetContext = ::BOOL( WINAPI * )( ::HANDLE );
    const auto fnSetContext{ reinterpret_cast< FnSetContext >( ::GetProcAddress( ::GetModuleHandleW( L"user32" ), "SetProcessDpiAwarenessContext" ) ) };
    if( fnSetContext != nullptr ) {
        fnSetContext( reinterpret_cast< ::HANDLE >( -4 ) ); // DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2
        return;
    }
    ::SetProcessDPIAware();
}


Dimension_ui Win32::GetMaximizedClientDimension()
{
    ::RECT workArea{};
    ::SystemParametersInfoW( SPI_GETWORKAREA, 0, &workArea, 0 );
    ::RECT chrome{ 0, 0, 0, 0 }; // window decoration extent for the windowed style
    ::AdjustWindowRect( &chrome, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX, FALSE );
    return { static_cast< unsigned int >( ( workArea.right - workArea.left ) - ( chrome.right - chrome.left ) ),
        static_cast< unsigned int >( ( workArea.bottom - workArea.top ) - ( chrome.bottom - chrome.top ) ) };
}


Position_i Win32::GetWorkAreaOrigin()
{
    ::RECT workArea{};
    ::SystemParametersInfoW( SPI_GETWORKAREA, 0, &workArea, 0 );
    return { workArea.left, workArea.top };
}


Win32::Handle Win32::_GetModuleHandle()
{
    return { ::GetModuleHandleW( nullptr ), false };
}


void Win32::_ShowWindow( const Handle & _wnd, const bool _show )
{
    ::ShowWindow( _wnd.As< ::HWND >(), _show ? SW_SHOW : SW_HIDE );
}


void Win32::_ResizeWindow( const Handle & _wnd, const Dimension_ui & _dimension )
{
    auto hWnd{ _wnd.As< ::HWND >() };
    ::RECT rect{ 0, 0, static_cast< LONG >( _dimension.width ), static_cast< LONG >( _dimension.height ) };
    ::AdjustWindowRect( &rect, ::GetWindowLong( hWnd, GWL_STYLE ), FALSE );
    ::SetWindowPos( hWnd, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top, SWP_NOZORDER | SWP_NOMOVE );
}


void Win32::_SetWindowPos( const Handle & _wnd, const Position_i & _position )
{
    ::SetWindowPos( _wnd.As< ::HWND >(), nullptr, _position.x, _position.y, 0, 0, SWP_NOZORDER | SWP_NOSIZE );
}


Dimension_ui Win32::_GetRelatedMonitorDimension( const Handle & _wnd )
{
    ::MONITORINFO monitorInfo{ sizeof( ::MONITORINFO ) };
    ::GetMonitorInfoW( ::MonitorFromWindow( _wnd.As< ::HWND >(), MONITOR_DEFAULTTOPRIMARY ), &monitorInfo );
    return { static_cast< unsigned int >( monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left ),
        static_cast< unsigned int >( monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top ) };
}


// ----------------

Win32::Handle::~Handle()
{
    if( handle != nullptr && mustBeClosed )
        ::CloseHandle( handle );
}


// ----------------

Win32::Windows::Windows( const std::wstring & _name, const Dimension_ui & _dimension, const bool _fullscreen, const bool _doubleBuffer )
    : m_class{ _CreateClass( _name ) }
    , m_dimension{ _fullscreen ? Dimension_ui{ static_cast< unsigned int >( ::GetSystemMetrics( SM_CXSCREEN ) ), static_cast< unsigned int >( ::GetSystemMetrics( SM_CYSCREEN ) ) } : _dimension }
    , m_wnd{ nullptr, false }
    , m_dc{ nullptr, false }
{   
    // create window:
    const_cast< Handle & >( m_wnd ).handle = ::CreateWindowExW( 0, _name.c_str(), _name.c_str(),
        _fullscreen ? WS_POPUP : ( WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX ), 0, 0, 0, 0,
        nullptr, nullptr, m_class.instance.As< ::HINSTANCE >(), nullptr );
    _ResizeWindow( m_wnd, m_dimension );

    // center by default:
    Center();

    // setup device context:
    const_cast< Handle & >( m_dc ).handle = ::GetDC( m_wnd.As< ::HWND >() );

    // set pixel format:
	::PIXELFORMATDESCRIPTOR pfdesc{
        sizeof( ::PIXELFORMATDESCRIPTOR ), 1, PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | ( _doubleBuffer ? PFD_DOUBLEBUFFER : ::DWORD{ 0 } ),
		PFD_TYPE_RGBA, 32, 0, 0, 0, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 24, 8, 0, PFD_MAIN_PLANE, 0, 0, 0, 0
	};
	::SetPixelFormat( m_dc.As< ::HDC >(), ::ChoosePixelFormat( m_dc.As< ::HDC >(), &pfdesc ), &pfdesc );

    // show window:
    Show();
}


Win32::Windows::~Windows()
{
    ::ReleaseDC( m_wnd.As< ::HWND >(), m_dc.As< ::HDC >() );
    ::DestroyWindow( m_wnd.As< ::HWND >() );
}


bool Win32::Windows::Dispatch()
{
    MSG msg;
    while( ::PeekMessageW( &msg, m_wnd.As< ::HWND >(), 0, 0, PM_REMOVE ) ) {
        if( msg.message == WM_CLOSE || ( msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE ) )
            return false;
        if( msg.message == WM_LBUTTONDOWN || msg.message == WM_LBUTTONUP )
            m_leftMouseButtonPressed = msg.message == WM_LBUTTONDOWN;
        if( msg.message == WM_RBUTTONDOWN || msg.message == WM_RBUTTONUP )
            m_rightMouseButtonPressed = msg.message == WM_RBUTTONDOWN;
        if( msg.message == WM_MBUTTONDOWN || msg.message == WM_MBUTTONUP )
            m_middleMouseButtonPressed = msg.message == WM_MBUTTONDOWN;
        // F10 (and Alt combinations) arrive as system key messages:
        const bool keyDown{ msg.message == WM_KEYDOWN || msg.message == WM_SYSKEYDOWN };
        const bool keyUp{ msg.message == WM_KEYUP || msg.message == WM_SYSKEYUP };
        if( ( keyDown || keyUp ) && msg.wParam < m_keyPressed.size() )
            m_keyPressed.at( msg.wParam ) = keyDown;
        if( ( keyDown || keyUp ) && msg.wParam == VK_F10 )
            continue; // keep the default handler from starting the (absent) system menu loop
        ::TranslateMessage( &msg );
        ::DispatchMessage( &msg );
    }
    return true;
}


void Win32::Windows::ShowCursor( const bool _show ) const
{
    ::ShowCursor( _show ? TRUE : FALSE );
}


Position_i Win32::Windows::CursorPosition() const
{
    ::POINT pos;
    ::GetCursorPos( &pos );
    ::ScreenToClient( m_wnd.As< ::HWND >(), &pos );
    return { pos.x, pos.y };
}


void Win32::Windows::SetCursorPosition( const Position_i & _position ) const
{
    ::POINT pos{ _position.x, _position.y };
    ::ClientToScreen( m_wnd.As< ::HWND >(), &pos );
    ::SetCursorPos( pos.x, pos.y );
}


void Win32::Windows::Show( const bool _show ) const
{
    _ShowWindow( m_wnd, _show );
}


void Win32::Windows::SetPos( const Position_i & _position ) const
{
    _SetWindowPos( m_wnd, _position );
}


void Win32::Windows::Resize( const Dimension_ui & _dimension ) const
{
    const_cast< Dimension_ui & >( m_dimension ) = _dimension;
    _ResizeWindow( m_wnd, m_dimension );
}


void Win32::Windows::Center() const
{
    const auto monitorDimension{ _GetRelatedMonitorDimension( m_wnd ) };
    SetPos( ( ( monitorDimension - m_dimension ) >> 1 ).As< Position_i, int >() );
}


// ----------------

Win32::Class::Class( const std::wstring & _name )
    : name{ _name }
    , instance{ _GetModuleHandle() }
{
    ::WNDCLASS wndClass{ 0 };
    wndClass.lpfnWndProc = []( ::HWND _hWnd, ::UINT _msg, ::WPARAM _wParam, ::LPARAM _lParam ) {
            if( _msg == WM_CLOSE || _msg == WM_DESTROY ) {
                if( _msg == WM_CLOSE )
                    ::PostMessageW( _hWnd, WM_CLOSE, 0, 0 );
                else
                    ::PostQuitMessage( 0 );
                return ::LRESULT{ 0 };
            }
            return ::DefWindowProc( _hWnd, _msg, _wParam, _lParam );
        };
    wndClass.hInstance = instance.As< ::HINSTANCE >();
    wndClass.lpszClassName = name.c_str();
    ::RegisterClassW( &wndClass );
}

Win32::Class::~Class()
{
    ::UnregisterClassW( name.c_str(), instance.As< ::HINSTANCE >() );
}


Win32::Class Win32::_CreateClass( const std::wstring & _name )
{
    return { _name };
}