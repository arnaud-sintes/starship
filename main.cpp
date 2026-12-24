#include "NanoVGRenderer.h"
#include "core/Timer.h"
#include "Game.h"
#include "Graphics.h"
#include "core/Packer.h"
#include "core/Macros.h"
#include "version.h"

// on the machines with two GPUs, asks the drivers for the powerful one:
extern "C" {
    __declspec( dllexport ) unsigned long NvOptimusEnablement{ 1 };
    __declspec( dllexport ) int AmdPowerXpressRequestHighPerformance{ 1 };
}


static int _Run( const int _argc, char * _argv[] )
{
    Game::Options options;
    auto quality{ Graphics::eQuality::automatic };
    bool showFps{ false }; // --fps: the frame rate information at the bottom left
    std::vector< double > screenshots; // TEMPORARY test option: --screenshot=2,5 saves screenshot1.bmp 2s after the start, screenshot2.bmp at 5s, then quits
    for( int i{ 1 }; i < _argc; i++ ) {
        const std::string_view argument{ _argv[ i ] };
        if( argument.starts_with( "--screenshot=" ) ) {
            std::istringstream list{ std::string{ argument.substr( 13 ) } };
            for( std::string item; std::getline( list, item, ',' ); )
                screenshots.emplace_back( std::stod( item ) );
        }
    }
    for( int i{ 1 }; i < _argc; i++ )
        if( std::string_view{ _argv[ i ] } == "--mines" ) // TEMPORARY test option: a sandbox with a layout of mines
            options.minesLayout = true;
        else if( std::string_view{ _argv[ i ] } == "--foreman" ) // TEMPORARY test option: straight to the stage 1 boss
            options.foreman = true;
        else if( std::string_view{ _argv[ i ] } == "--cheats" ) // the F9 and F10 test keys
            options.cheats = true;
        else if( std::string_view{ _argv[ i ] } == "--fps" ) // the frame rate information
            showFps = true;
        else if( std::string_view{ _argv[ i ] } == "--quality=low" ) // for the weak GPUs (the game also falls back to it by itself)
            quality = Graphics::eQuality::low;
        else if( std::string_view{ _argv[ i ] } == "--quality=high" ) // whatever it costs
            quality = Graphics::eQuality::high;
        else if( std::string_view{ _argv[ i ] } == "--stocks" ) // TEMPORARY test option: free play with big stocks of missiles and mines
            options.stocks = true;
        else if( std::string_view{ _argv[ i ] } == "--maxed" ) // TEMPORARY test option: the ship and the weapons at their maximum
            options.maxed = true;
        else if( std::string_view{ _argv[ i ] } == "--upgrades" ) // TEMPORARY test option: the ship upgrade screen
            options.upgrades = true;
        else if( std::string_view{ _argv[ i ] } == "--singularity" ) // TEMPORARY test option: a sandbox deploying singularities again and again
            options.singularity = true;
        else if( std::string_view{ _argv[ i ] } == "--warden" ) // TEMPORARY test option: straight to the stage 2 boss
            options.warden = true;

    const bool fullscreen{ true };
    Win32::SetDpiAware();

    // the game is designed at a fixed logical HEIGHT: the gameplay scale is identical
    // on every monitor, the logical width follows the screen aspect ratio so the frame
    // always fills it edge to edge (no bars); windowed mode covers the whole work area
    constexpr unsigned int logicalHeight{ 900 };

    Win32::Windows window{ L"Starship v" + std::wstring{ _ToWideString( __ToString( VERSION ) ) },
        Win32::GetMaximizedClientDimension(), fullscreen };
    if( !fullscreen )
        window.SetPos( Win32::GetWorkAreaOrigin() );
    const View view{ logicalHeight, window.GetDimension() };
    window.ShowCursor( false );
    auto & timer{ Timer::GetInstance() }; // init nano precision
    OpenGL ogl{ window };
    NanoVGRenderer nanoVG{ ogl };
    ogl.MakeCurrent().SetSwapInterval( 0 ); // frame pacing is owned by the Timer, don't let SwapBuffers block on vsync
    const auto resources{ Packer::UnPack( "./resource.dat" ) };
    if( !resources )
        return -1;
    nanoVG.CreateFont( "openSans", resources->find( "OpenSans-Light.ttf" )->second );
    nanoVG.CreateFont( "openSansBold", resources->find( "OpenSans-ExtraBold.ttf" )->second );
    nanoVG.CreateFont( "sourceCodePro", resources->find( "SourceCodePro-Regular.ttf" )->second );

    std::unique_ptr< Graphics > graphics;
    {
        const auto context{ ogl.MakeCurrent() };
        graphics = std::make_unique< Graphics >( nanoVG, view, quality );
    }

    const unsigned long long frameRate{ 60 }; // 60 fps render target
    const unsigned long long tickRate{ 60 }; // fixed simulation rate
    Game game{ window, view, *resources, static_cast< int >( tickRate ), options };

    // fixed-timestep simulation, decoupled from rendering: the accumulator collects
    // wall-clock time and the world ticks at exactly tickRate, so a late frame
    // triggers catch-up ticks instead of slowing the game down (its slow motions are
    // asked for: the time goes slower, the ticks stay the same)
    const unsigned long long tickDuration{ 1'000'000'000ull / tickRate };
    const unsigned long long maxCatchUp{ 5 * tickDuration }; // under sustained overload, slow down rather than spiral
    unsigned long long accumulator{ tickDuration }; // simulate the first tick immediately
    unsigned long long lastTime{ timer.Get() };
    const auto startTime{ lastTime };
    size_t shotsTaken{ 0 };

    Timer::FpsContext fpsContext{ frameRate };
    while( window.Dispatch() ) {
        const auto temper{ timer.Temper( fpsContext ) };

        // simulation:
        const auto currentTime{ timer.Get() };
        const auto elapsed{ currentTime - lastTime };
        const auto pace{ game.Pace( static_cast< double >( elapsed ) * 1e-9 ) };
        accumulator = std::min( accumulator + ( pace < 1 ? static_cast< unsigned long long >( static_cast< double >( elapsed ) * pace ) : elapsed ), maxCatchUp );
        lastTime = currentTime;
        while( accumulator >= tickDuration ) {
            accumulator -= tickDuration;
            game.Tick();
        }

        // rendering (between two ticks in slow motion, otherwise the picture would jerk):
        const auto context{ ogl.MakeCurrent() };
        graphics->BeginFrame();
        game.Draw( *graphics, { pace, pace < 1 ? static_cast< double >( accumulator ) / tickDuration : 0 } );
        if( showFps ) { // of the previous frames
            const auto & fpsState{ fpsContext.Update() };
            const std::string fps{ std::format( "FPS {:.3}  |  CPU {:.3}%  |  GPU {:.2f} ms{}{}", fpsState.avgFrameRate, fpsState.avgConsumption, graphics->GpuMilliseconds(),
                graphics->LowQuality() ? "  |  LOW QUALITY" : "", fpsState.frameDropped ? "  |  FRAME DROPPED" : "" ) };
            graphics->CreateFrame().Text( { 6, graphics->Screen().v - 4 }, "sourceCodePro", 13, fps, { 1, 1, 1, fpsState.frameDropped ? 0.9 : 0.4 }, NanoVGRenderer::Frame::eTextAlign::bottomLeft );
        }
        graphics->EndFrame();
        temper.Update(); // everything is sent to the GPU
        if( shotsTaken < screenshots.size() && static_cast< double >( currentTime - startTime ) * 1e-9 >= screenshots.at( shotsTaken ) ) {
            context.SaveScreenshot( std::format( "screenshot{}.bmp", ++shotsTaken ) );
            if( shotsTaken == screenshots.size() )
                break;
        }
    }

    const auto context{ ogl.MakeCurrent() }; // to free the GPU objects
    graphics.reset();
    return 0;
}


int main( const int _argc, char * _argv[] )
{
    try {
        return _Run( _argc, _argv );
    }
    catch( const std::exception & _exception ) {
        std::cerr << _exception.what() << std::endl;
        Win32::ShowError( _exception.what() );
        return -1;
    }
}
