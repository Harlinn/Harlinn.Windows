#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

namespace AlienWave
{
    /// <summary>
    /// A renderable game object. Coordinates denote its center.
    /// </summary>
    struct Object
    {
        /// <summary>The horizontal center in logical coordinates.</summary>
        float x = 0.0f;
        /// <summary>The vertical center in logical coordinates.</summary>
        float y = 0.0f;
        /// <summary>Whether this object is currently active.</summary>
        bool alive = false;
    };

    /// <summary>
    /// A Space Invaders.
    /// </summary> 
    /// <remarks> The origin is at the top left and the y axis points down. 
    /// Update uses fixed simulation steps. References returned by accessors remain valid until the Game is
    /// destroyed, but their contents change as the game advances.
    /// </remarks>
    class Game
    {
    public:
        /// <summary>
        /// The logical playfield width.
        /// </summary>
        static constexpr float Width = 800.0f;

        /// <summary>
        /// The logical playfield height.
        /// </summary>
        static constexpr float Height = 600.0f;

        /// <summary>
        /// The player's collision and rendering width.
        /// </summary>
        static constexpr float PlayerWidth = 36.0f;
        /// <summary>
        /// The player's collision and rendering height.
        /// </summary>
        static constexpr float PlayerHeight = 20.0f;
        /// <summary>
        /// An enemy's collision and rendering width.
        /// </summary>
        static constexpr float EnemyWidth = 32.0f;
        /// <summary>
        /// An enemy's collision and rendering height.
        /// </summary>
        static constexpr float EnemyHeight = 24.0f;
        /// <summary>
        /// A projectile's collision and rendering width.
        /// </summary>
        static constexpr float ShotWidth = 4.0f;
        /// <summary>
        /// A projectile's collision and rendering height.
        /// </summary>
        static constexpr float ShotHeight = 12.0f;
        /// <summary>
        /// The number of formation columns.
        /// </summary>
        static constexpr std::size_t EnemyColumns = 8;
        /// <summary>
        /// The number of formation rows.
        /// </summary>
        static constexpr std::size_t EnemyRows = 5;
        /// <summary>
        /// The maximum number of simultaneous player projectiles.
        /// </summary>
        static constexpr std::size_t MaxPlayerShots = 16;
        /// <summary>
        /// The maximum number of simultaneous enemy projectiles.
        /// </summary>
        static constexpr std::size_t MaxEnemyShots = 32;
        /// <summary>
        /// The number of waves needed to win.
        /// </summary>
        static constexpr int FinalWave = 3;
        /// <summary>
        /// The maximum elapsed time accepted by one Update call, in
        /// seconds.
        /// </summary>
        static constexpr float MaxUpdateSeconds = 0.25f;
    private:
        static constexpr double StepSeconds = 1.0 / 120.0;
        static constexpr float StepTime = static_cast< float >( StepSeconds );
        static constexpr float PlayerSpeed = 280.0f;
        static constexpr float PlayerShotSpeed = 380.0f;
        static constexpr float EnemyShotSpeed = 190.0f;
        static constexpr float PlayerFireInterval = 0.25f;
        static constexpr float EnemyFireInterval = 0.9f;
        static constexpr float EnemyDescent = 18.0f;

        float playerX_ = 0.0f;
        int lives_ = 0;
        int score_ = 0;
        int wave_ = 0;
        bool paused_ = false;
        bool gameOver_ = false;
        bool won_ = false;
        double accumulator_ = 0.0;
        float invulnerability_ = 0.0f;
        float playerFireTimer_ = 0.0f;
        float enemyFireTimer_ = 0.0f;
        int direction_ = 1;
        std::size_t nextEnemyColumn_ = 0;
        std::array<Object, EnemyRows* EnemyColumns> enemies_{};
        std::array<Object, MaxPlayerShots> playerShots_{};
        std::array<Object, MaxEnemyShots> enemyShots_{};
    
    public:
        /// <summary>
        /// Constructs a new game in its initial state.
        /// </summary>
        Game( ) 
        { 
            Reset( ); 
        }

        /// <summary>
        /// Restarts the game, including score, lives, wave, and
        /// timing.
        /// </summary>
        void Reset( )
        {
            playerX_ = Width / 2.0f;
            lives_ = 3;
            score_ = 0;
            wave_ = 1;
            paused_ = false;
            gameOver_ = false;
            won_ = false;
            accumulator_ = 0.0;
            invulnerability_ = 0.0f;
            StartWave( );
        }

        /// <summary>
        /// Advances the simulation using fixed time steps.
        /// </summary>
        /// <param name="seconds">
        /// Elapsed seconds; invalid or non-positive values are
        /// ignored; values above MaxUpdateSeconds are clamped.
        /// </param> 
        /// <param name="left">
        /// Whether left movement is held.
        /// </param> 
        /// <param name="right">
        /// Whether right movement is held.
        /// </param> 
        /// <param name="fire">
        /// Whether firing is held.
        /// </param> 
        /// <remarks> 
        /// Opposing movement inputs cancel. Time is discarded while 
        /// paused or after the game ends. Each completed fixed step 
        /// uses the inputs of the call that completes it, including 
        /// any fractional time carried over from an earlier call. 
        /// The same inputs and elapsed times produce the same state.
        /// </remarks>
        void Update( float seconds, bool left, bool right, bool fire )
        {
            if ( paused_ || gameOver_ || !std::isfinite( seconds ) || seconds <= 0.0f )
            {
                return;
            }
            accumulator_ += static_cast< double >( ( std::min )( seconds, MaxUpdateSeconds ) );
            while ( accumulator_ >= StepSeconds && !gameOver_ )
            {
                accumulator_ -= StepSeconds;
                Step( left, right, fire );
            }
            if ( gameOver_ )
            {
                accumulator_ = 0.0;
            }
        }

        /// <summary>Toggles pause while the game is active; a finished game remains
        /// finished.</summary>
        void TogglePause( )
        {
            if ( !gameOver_ )
            {
                paused_ = !paused_;
            }
        }

        /// <summary>
        /// Gets the player's horizontal center.
        /// </summary>
        /// <returns>
        /// The x coordinate in logical units.
        /// </returns>
        float PlayerX( ) const noexcept 
        { 
            return playerX_; 
        }
        /// <summary>
        /// Gets the player's vertical center.
        /// </summary>
        /// <returns>
        /// The y coordinate in logical units.
        /// </returns>
        float PlayerY( ) const noexcept 
        { 
            return Height - 40.0f; 
        }
        /// <summary>
        /// Gets the remaining lives.
        /// </summary>
        /// <returns>
        /// The number of lives, or zero after projectile defeat.
        /// </returns>
        int Lives( ) const noexcept 
        { 
            return lives_; 
        }
        /// <summary>
        /// Gets the accumulated score.
        /// </summary>
        /// <returns>
        /// Ten points per destroyed enemy.
        /// </returns>
        int Score( ) const noexcept 
        { 
            return score_; 
        }
        /// <summary>
        /// Gets the current wave.
        /// </summary>
        /// <returns>
        /// The one-based wave number.
        /// </returns>
        int Wave( ) const noexcept 
        { 
            return wave_; 
        }
        /// <summary>
        /// Gets the pause state.
        /// </summary>
        /// <returns>
        /// True when the game is paused.
        /// </returns>
        bool Paused( ) const noexcept 
        { 
            return paused_; 
        }
        /// <summary>
        /// Gets the terminal state.
        /// </summary>
        /// <returns>
        /// True after either victory or defeat.
        /// </returns>
        bool GameOver( ) const noexcept 
        { 
            return gameOver_; 
        }
        /// <summary>
        /// Distinguishes victory from defeat.
        /// </summary>
        /// <returns>
        /// True if the final wave was cleared.
        /// </returns>
        bool Won( ) const noexcept 
        { 
            return won_; 
        }
        /// <summary>
        /// Gets the player's temporary protection after being hit.
        /// </summary>
        /// <returns>
        /// True while enemy shots cannot damage the player.
        /// </returns>
        bool Invulnerable( ) const noexcept 
        { 
            return invulnerability_ > 0.0f; 
        }
        /// <summary>
        /// Gets the formation in row-major order.
        /// </summary>
        /// <returns>
        /// A reference to the fixed-size array of enemies; inactive 
        /// entries have alive set to false.
        /// </returns>
        const std::array<Object, EnemyRows* EnemyColumns>& Enemies( ) const noexcept
        {
            return enemies_;
        }
        /// <summary>
        /// Gets the player projectile pool.
        /// </summary>
        /// <returns>
        /// A reference to the fixed-size array; inactive entries have alive
        /// set to false.
        /// </returns>
        const std::array<Object, MaxPlayerShots>& PlayerShots( ) const noexcept
        {
            return playerShots_;
        }
        /// <summary>
        /// Gets the enemy projectile pool.
        /// </summary>
        /// <returns>
        /// A reference to the fixed-size array; inactive entries have alive
        /// set to false.
        /// </returns>
        const std::array<Object, MaxEnemyShots>& EnemyShots( ) const noexcept
        {
            return enemyShots_;
        }

    private:
        void StartWave( )
        {
            for ( std::size_t row = 0; row < EnemyRows; ++row )
            {
                for ( std::size_t column = 0; column < EnemyColumns; ++column )
                {
                    enemies_[ row * EnemyColumns + column ] = 
                    {
                        225.0f + static_cast< float >( column ) * 50.0f,
                        75.0f + static_cast< float >( row ) * 38.0f, true 
                    };
                }
            }
            playerShots_ = {};
            enemyShots_ = {};
            playerFireTimer_ = 0.0f;
            enemyFireTimer_ = EnemyFireInterval;
            direction_ = 1;
            nextEnemyColumn_ = 0;
        }

        static bool Overlaps( float x1, float y1, float width1, float height1, float x2, float y2, float width2, float height2 ) noexcept
        {
            return std::abs( x1 - x2 ) <= ( width1 + width2 ) * 0.5f && std::abs( y1 - y2 ) <= ( height1 + height2 ) * 0.5f;
        }

        template <std::size_t N>
        static void Spawn( std::array<Object, N>& shots, float x, float y )
        {
            for ( auto& shot : shots )
            {
                if ( !shot.alive )
                {
                    shot = { x, y, true };
                    return;
                }
            }
        }

        void FireEnemyShot( )
        {
            for ( std::size_t offset = 0; offset < EnemyColumns; ++offset )
            {
                const auto column = ( nextEnemyColumn_ + offset ) % EnemyColumns;
                for ( std::size_t row = EnemyRows; row > 0; --row )
                {
                    const auto& enemy = enemies_[ ( row - 1 ) * EnemyColumns + column ];
                    if ( enemy.alive )
                    {
                        Spawn( enemyShots_, enemy.x, enemy.y + ( EnemyHeight + ShotHeight ) * 0.5f );
                        nextEnemyColumn_ = ( column + 1 ) % EnemyColumns;
                        return;
                    }
                }
            }
        }

        void Step( bool left, bool right, bool fire )
        {
            if ( left != right )
            {
                playerX_ += ( right ? 1.0f : -1.0f ) * PlayerSpeed * StepTime;
                playerX_ = ( std::clamp )( playerX_, PlayerWidth * 0.5f, Width - PlayerWidth * 0.5f );
            }
            invulnerability_ = ( std::max )( 0.0f, invulnerability_ - StepTime );
            playerFireTimer_ = ( std::max )( 0.0f, playerFireTimer_ - StepTime );
            if ( fire && playerFireTimer_ <= 0.0f )
            {
                Spawn( playerShots_, playerX_, PlayerY( ) - ( PlayerHeight + ShotHeight ) * 0.5f );
                playerFireTimer_ = PlayerFireInterval;
            }

            float leftEdge = Width;
            float rightEdge = 0.0f;
            for ( const auto& enemy : enemies_ )
            {
                if ( enemy.alive )
                {
                    leftEdge = ( std::min )( leftEdge, enemy.x - EnemyWidth * 0.5f );
                    rightEdge = ( std::max )( rightEdge, enemy.x + EnemyWidth * 0.5f );
                }
            }
            const float distance = static_cast< float >( direction_ ) * ( 45.0f + 12.0f * static_cast< float >( wave_ - 1 ) ) * StepTime;
            const bool bounce = leftEdge + distance < 0.0f || rightEdge + distance > Width;
            for ( auto& enemy : enemies_ )
            {
                if ( enemy.alive )
                {
                    if ( bounce )
                    {
                        enemy.y += EnemyDescent;
                    }
                    else
                    {
                        enemy.x += distance;
                    }
                    if ( enemy.y + EnemyHeight * 0.5f >= PlayerY( ) - PlayerHeight * 0.5f )
                    {
                        gameOver_ = true;
                    }
                }
            }
            if ( bounce )
            {
                direction_ = -direction_;
            }
            if ( gameOver_ )
            {
                return;
            }

            enemyFireTimer_ -= StepTime;
            if ( enemyFireTimer_ <= 0.0f )
            {
                FireEnemyShot( );
                enemyFireTimer_ = EnemyFireInterval;
            }

            for ( auto& shot : playerShots_ )
            {
                if ( !shot.alive )
                {
                    continue;
                }
                shot.y -= PlayerShotSpeed * StepTime;
                for ( auto& enemy : enemies_ )
                {
                    if ( enemy.alive &&
                        Overlaps( shot.x, shot.y, ShotWidth, ShotHeight, enemy.x, enemy.y,
                            EnemyWidth, EnemyHeight ) )
                    {
                        shot.alive = false;
                        enemy.alive = false;
                        score_ += 10;
                        break;
                    }
                }
                if ( shot.y + ShotHeight * 0.5f < 0.0f )
                {
                    shot.alive = false;
                }
            }
            for ( auto& shot : enemyShots_ )
            {
                if ( !shot.alive )
                {
                    continue;
                }
                shot.y += EnemyShotSpeed * StepTime;
                if ( invulnerability_ <= 0.0f &&
                    Overlaps( shot.x, shot.y, ShotWidth, ShotHeight, playerX_, PlayerY( ),
                        PlayerWidth, PlayerHeight ) )
                {
                    shot.alive = false;
                    --lives_;
                    invulnerability_ = 1.0f;
                    if ( lives_ == 0 )
                    {
                        gameOver_ = true;
                    }
                }
                if ( shot.y - ShotHeight * 0.5f > Height )
                {
                    shot.alive = false;
                }
            }
            if ( gameOver_ )
            {
                return;
            }
            if ( std::none_of( enemies_.begin( ), enemies_.end( ), []( const Object& enemy ) { return enemy.alive; } ) )
            {
                if ( wave_ == FinalWave )
                {
                    won_ = true;
                    gameOver_ = true;
                }
                else
                {
                    ++wave_;
                    StartWave( );
                }
            }
        }
    };
} // namespace AlienWave
