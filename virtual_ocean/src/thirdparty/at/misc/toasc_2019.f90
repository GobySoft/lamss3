PROGRAM TOASC

  ! === BLOCK INFO ===
  ! Block 1   -- Record length, Title
  ! Block 2   -- Plot Type
  ! Block 3   -- Vector lengths (int) + Attenuation (float)

  ! Block 4   -- Frequency Vector   (64-bit)
  ! Block 5   -- Theta Vector       (32-bit)
  ! Block 6   -- Source.X Vector    (32-bit)
  ! Block 7   -- Source.Y Vector    (32-bit)
  ! Block 8   -- Source.Z Vector    (32-bit)
  ! Block 9   -- Receiver.Z Vector  (32-bit)
  ! Block 10  -- Receiver.R Vector  (32-bit)
  ! === END BLOCK INFO ===
  ! ======================


  ! === VARIABLE DEFS ===
  IMPLICIT NONE

  INTEGER               :: LRecL  
  CHARACTER (LEN=80)    :: Title, FileName

  CHARACTER (LEN=10)    :: PlotType

  INTEGER               :: Nfreq, Ntheta,   Nsx, Nsy, Nsz,   Nrz, Nrr
  REAL (KIND=4)         :: Atten


  REAL (KIND=8),  ALLOCATABLE   :: freqVec(:)
  REAL (KIND=4),  ALLOCATABLE   :: thetaVec(:),   sxVec(:), syVec(:), szVec(:),   rzVec(:), rrVec(:)

  REAL (KIND=4)   DeltaR, xs, ys
  ! === END VARIABLE DEFS ===
  ! =========================


  ! === FILE/BUFFER DEFS ===
  INTEGER   SHDFIL, ASCFIL,   IAllocStat, IOStat
  PARAMETER ( ASCFIL = 26 )

  COMPLEX, ALLOCATABLE :: P(:)

  INTEGER itheta, is, ir, IREC
  ! === END FILE/BUFFER DEFS ===
  ! ============================


  ! === READ HEADER ===
  SHDFIL = 25
  FileName = 'SHDFIL'

  ! >>> Read record length, then open file with LRecL
  OPEN( UNIT = SHDFIL,   FILE = FileName, STATUS = 'OLD', ACCESS = 'DIRECT', FORM = 'UNFORMATTED', RECL = 4, IOSTAT = IOStat )
  IF ( IOStat /= 0 ) PRINT *,  'Unable to open shade file' !ERROUT( PRTFile, 'F', 'ReadHeader', 'Unable to open shade file' )
  READ( SHDFIL, REC = 1 ) LRecL
  CLOSE( UNIT = SHDFIL )
  OPEN(  UNIT = SHDFIL,   FILE = FileName, STATUS = 'OLD', ACCESS = 'DIRECT', FORM = 'UNFORMATTED', RECL = 4 * LRecL )


  READ( SHDFIL, REC = 1 ) LRecl, Title                                     !
  READ( SHDFIL, REC = 2 ) PlotType                                         ! READ( SHDFIL, REC = 2 ) PlotType, xs, ys
  READ( SHDFIL, REC = 3 ) Nfreq, Ntheta, Nsx, Nsy, Nsz, Nrz, Nrr, Atten    ! READ( SHDFIL, REC = 3 ) Freq, Ntheta, Nsd, Nrd, Nr, atten

  ALLOCATE( freqVec( Nfreq ),   &
            thetaVec( Ntheta ), &
            sxVec( Nsx ), syVec( Nsy ), szVec( Nsz ), &
            rzVec( Nrz ), rrVec( Nrr ), &
            Stat = IAllocStat )
  ! ALLOCATE( sd( Nsd ), rd( Nrd ), R( Nr ), theta( Ntheta ), Stat = IAllocStat )
  IF ( IAllocStat /= 0 ) PRINT *, 'Too many source/receiver combinations' !ERROUT( PRTFile, 'F', 'RDHEAD', 'Too many source/receiver combinations' )

  READ( SHDFIL, REC = 4 )  freqVec
  READ( SHDFIL, REC = 5 )  thetaVec
  READ( SHDFIL, REC = 6 )  sxVec
  READ( SHDFIL, REC = 7 )  syVec
  READ( SHDFIL, REC = 8 )  szVec
  READ( SHDFIL, REC = 9 )  rzVec
  READ( SHDFIL, REC = 10 ) rrVec

  ! READ( SHDFIL, REC = 4 ) theta
  ! READ( SHDFIL, REC = 5 ) sd
  ! READ( SHDFIL, REC = 6 ) rd
  ! READ( SHDFIL, REC = 7 ) R

  ! xs = xs / 1000.0   ! convert to km
  ! ys = ys / 1000.0

  DeltaR = rrVec( Nrr ) - rrVec( Nrr - 1 )

  ! Assuming single source, post sx,sy in km:
  xs = sxVec(1) / 1000.0
  ys = syVec(1) / 1000.0

  ! === END READ HEADER ===
  ! =======================


  ! === WRITE ASCFIL HEADER ===
  OPEN( FILE = 'ASCFIL', UNIT = ASCFIL, FORM = 'FORMATTED' )

  WRITE( ASCFIL, '( A80 )' ) Title
  WRITE( ASCFIL, * ) '''', PlotType, '''', xs, ys
  WRITE( ASCFIL, * ) freqVec(1), Ntheta, Nsz, Nrz, Nrr, Atten
  WRITE( ASCFIL, '( 6E13.5 )' ) thetaVec( 1 : Ntheta )
  WRITE( ASCFIL, '( 6E13.5 )' ) szVec(    1 : Nsz    )
  WRITE( ASCFIL, '( 6E13.5 )' ) rzVec(    1 : Nrz    )
  WRITE( ASCFIL, '( 6E13.5 )' ) rrVec(    1 : Nrr    )
  ! === END WRITE ASCFIL HEADER ===
  ! ===============================


  ! === WRITE ASCFIL PRESSURES ===
  ! ! Main loop: convert pressure surfaces for each s/r combo
  ALLOCATE( P( Nrr ) )

  DO itheta = 1, Ntheta
    DO is = 1, Nsz
      IREC = 7 + ( itheta - 1 ) * Nsz * Nrz + ( is - 1 ) * Nrz

      DO ir = 1, Nrz
        IREC = IREC + 1
        READ( SHDFIL, REC = IREC ) P
        WRITE( *, * ) itheta, is, ir, szVec( is ), rzVec( ir )
        WRITE( ASCFIL, '( 6E13.5 )' ) P
      END DO

    END DO
  END DO

  CLOSE( ASCFIL )
  ! === END WRITE ASCFIL PRESSURES ===
  ! ==================================


  STOP
END PROGRAM TOASC