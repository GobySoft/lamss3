#!/usr/bin/env python3

'''
Reader for Bellhop ENV (environment) files
'''

import numpy as np

def read_env( envfil , model ):
  '''
  Read an environmental file

  Models:

    'SCOOTER', 'KRAKEN', 'KRAKENC', 'KRAKEL', 'SPARC'
    'BELLHOP3D','BELLHOP'

  Returns dictonary with organized data
  '''

  # should check here that model is one of the known ones

  print( '' )
  print( '' )
  print( '' )
  print( '__________________________________________________________________' )

  if not envfil == 'ENVFIL' and not envfil[-4:] == '.env':
    envfil = envfil + '.env' # append extension

  model = model.upper()   # convert to uppercase

  TitleEnv, freq, SSP, Bdry, fid = read_env_core( envfil )    # read in the environmental file

  cInt = {}
  Pos  = {'s':{},'r':{}}
  Beam = {'alpha':{},'Box':{}}

  if model in ['SCOOTER', 'KRAKEN', 'KRAKENC', 'KRAKEL', 'SPARC']:
    cInt = {}

    line = fid.readline().split()
    cInt['Low']   = np.float64(line[0])   # lower phase speed limit
    cInt['High']  = np.float64(line[1])   # upper phase speed limit
    print( '\n cLow = %8.1f m/s  cHigh = %8.1f m/s\n' % (cInt['Low'], cInt['High']) )
    # fgetl( fid );

    RMax  = np.float64(fid.readline().split()[0])   # read max range, Rmax
    print( 'RMax = %f km \n' % (RMax) )
    # fgetl( fid );

  else:   # dummy values for BELLHOP
    cInt['Low']  = 1500
    cInt['High'] = 1e9
    RMax         = 100

  # BELLHOP3D has x-y coordinates of sources as well
  if model == 'BELLHOP3D':
    sx, sy, Nsx, Nsy = readsxsy( fid )
    Pos['s']['x'] = sx
    Pos['s']['y'] = sy
    Pos['Nsx']    = Nsx
    Pos['Nsy']    = Nsy

  # !!! check: does this delete Pos.s.x, etc. when executed
  Pos.update(readszrz( fid ))                           # read in the source and receiver depths

  if model == 'BELLHOP':
    Pos['r']['range'] = readr( fid )     # read in receiver ranges
    Pos['Nrr']        = len( Pos['r']['range'] )
    Beam              = read_bell( fid, Bdry, freq, Bdry['Bot']['depth'], Bdry['Top']['depth'], Pos['r']['range'][-1] )
  elif model == 'BELLHOP3D':
    Pos['r']['range'] = readr( fid )     # read in receiver ranges
    Pos['Nrr']        = len( Pos['r']['range'] )
    Pos['theta']      = readtheta( fid )
    Pos['Ntheta']     = len( Pos['theta'] )
    Beam              = read_bell( fid, Bdry, freq, Bdry['Bot']['depth'], Bdry['Top']['depth'], Pos['r']['range'][-1] )
  else:   # dummy value for models that don't use Beam parameters
    Beam['RunType']   = 'CG'
    Beam['Nbeams']    = 0
    Beam['alpha'][0]  = -15
    Beam['alpha'][1]  = +15
    Beam['Box']['z']  = 1.05 * np.max( Pos['r']['z'] )
    Beam['Box']['r']  = 1.05 * RMax
    Beam['deltas']    = 0
    Pos['r']['range'] = np.linspace( 0, RMax, 501 )   # set up receiver range vector

  Env = {'TitleEnv':TitleEnv,
         'freq':freq,
         'SSP':SSP,
         'Bdry':Bdry,
         'Pos':Pos,
         'Beam':Beam,
         'cInt':cInt,
         'RMax':RMax,
         'fid':fid,
         }

  return Env


def read_env_core( envfil ):
  '''
  Read the environmental file
  '''

  # global HV NFirstAcoustic NLastAcoustic
  # global alphaR betaR rhoR alphaI betaI

  # defaults
  alphaR = 1500
  betaR  = 0
  rhoR   = 1
  alphaI = 0
  betaI  = 0

  NFirstAcoustic = 0

  Bdry = {'Top':{},'Bot':{}}

  Bdry['Top']['cp']  = 0.0
  Bdry['Top']['cs']  = 0.0
  Bdry['Top']['rho'] = 0.0
  Bdry['Bot']['cp']  = 2000.0
  Bdry['Bot']['cs']  = 0.0
  Bdry['Bot']['rho'] = 2.0

  # with open(envfil,'r') as fid:
  fid = open(envfil,'r')

  # Extract letters between the quotes
  TitleEnv = fid.readline().split("'")[1]
  print(TitleEnv)
  # disp( TitleEnv )

  freq     = np.float64(fid.readline().split()[0])
  print( 'Frequency = %d Hz \n' % (freq) )

  SSP = {}

  SSP['NMedia']   = np.int32(fid.readline().split()[0])
  print( 'Number of media = %i \n\n' % (SSP['NMedia']) )

  # # Extract option letters between the quotes
  Bdry['Top']['Opt']   = list(fid.readline().split("'")[1].ljust(7))

  # convert the deprecated '*' option to '~'
  if Bdry['Top']['Opt'][4] == '*':
    Bdry['Top']['Opt'][4] = '~'

  SSPType           = Bdry['Top']['Opt'][0]
  Bdry['Top']['BC'] = Bdry['Top']['Opt'][1]
  AttenUnit         = Bdry['Top']['Opt'][2:4]

  #     *** SSP approximation options ***

  SSPTypes = {'N':'    N2-Linear approximation to SSP',
              'C':'    C-Linear approximation to SSP',
              'P':'    PCHIP approximation to SSP',
              'S':'    Spline approximation to SSP',
              'Q':'    Quadrilateral approximation to range-dependent SSP',
              'H':'    Hexahedral approximation to range and depth dependent SSP',
              'A':'    Analytic SSP option',
              }

  if SSPType in SSPTypes.keys():
    print(SSPTypes[SSPType])
  else:
    fid.close()
    raise ValueError('Fatal error: Unknown option for SSP approximation')

  #     *** Attenuation options ***

  AttenUnits = {'N':'    Attenuation units: nepers/m',
                'F':'    Attenuation units: dB/mkHz',
                'M':'    Attenuation units: dB/m',
                'W':'    Attenuation units: dB/wavelength',
                'Q':'    Attenuation units: Q',
                }

  if AttenUnit[0] in AttenUnits.keys():
    print(AttenUnits[AttenUnit[0]])
  else:
    fid.close()
    raise ValueError('Fatal error: Unknown attenuation units')

  #     *** optional addition of volume attenuation using standard formulas

  if len( Bdry['Top']['Opt'] ) >= 4 :

    if Bdry['Top']['Opt'][3]=='T':
      print('    THORP attenuation added')
    elif Bdry['Top']['Opt'][3]=='F':
      print('    Francois-Garrison attenuation added')
      line = fid.readline().split()

      SSP['T']     = np.float64(line[0]) #fscanf( fid, '%f', 1 );
      SSP['S']     = np.float64(line[1]) #fscanf( fid, '%f', 1 );
      SSP['pH']    = np.float64(line[2]) #fscanf( fid, '%f', 1 );
      SSP['z_bar'] = np.float64(line[3]) #fscanf( fid, '%f', 1 );

      print('        T =  %4.1f degrees   S = %4.1f psu   pH = %4.1f   z_bar = %6.1 m \n'
            % (SSP['T'], SSP['S'], SSP['pH'], SSP['z_bar']))

  if len( Bdry['Top']['Opt'] ) >= 5 :
    if Bdry['Top']['Opt'][4]=='*':
      print('    Development options enabled')

  Bdry['Top']['cp'], Bdry['Top']['cs'], Bdry['Top']['rho'], _, Bdry['Top']['HS'] = topbot( fid, freq, Bdry['Top']['BC'], AttenUnit )

  #%% main loop to readin in SSP
  print( '\n   z (m)   alphaR (m/s)    betaR     rho (g/cm^3)  alphaI      betaI \n' )
  SSP['z']   = []
  SSP['c']   = []
  SSP['cs']  = []
  SSP['rho'] = []

  Loc = np.zeros(SSP['NMedia'])

  SSP['N']     = []
  SSP['sigma'] = []
  SSP['depth'] = []
  SSP['raw']   = []
  SSP['depth'] = [0]

  SSP['Npts'] = []

  for medium in range(SSP['NMedia']):
    if medium == 0 :
      Loc[medium] = 0
    else:
      Loc[medium] = Loc[medium - 1]  + SSP['Npts'][medium - 1]
    # end

    # number of points in finite-difference grid
    line = fid.readline().split()
    SSP['N'].append(     np.int32(  line[0])) #fscanf( fid, '%i', 1 )
    SSP['sigma'].append( np.float64(line[1])) #fscanf( fid, '%f', 1 )
    SSP['depth'].append( np.float64(line[2])) #fscanf( fid, '%f', 1 )

    SSP['raw'].append({'z':[],
                       'alphaR':[],
                       'alphaI':[],
                       'betaR':[],
                       'betaI':[],
                       'rho':[],
                       })


    print( '    ( Number of pts = %i  Roughness = %6.2f  Depth = %8.2f ) \n'
          % ( SSP['N'][medium], SSP['sigma'][medium], SSP['depth'][medium+1] ))
    # fgetl( fid );

    # read in the SSP

    for ii in range(999):
      line = fid.readline().split('/')[0].split()

      if len(line)<6:
        for jj in range(len(line),6):
          line.append(np.nan)

      ztmp   = np.float64(line[0]) # fscanf( fid, '%f', 1 );
      alphaR = np.float64(line[1]) # fscanf( fid, '%f', 1 );
      betaR  = np.float64(line[2]) # fscanf( fid, '%f', 1 );
      rhoR   = np.float64(line[3]) # fscanf( fid, '%f', 1 );
      alphaI = np.float64(line[4]) # fscanf( fid, '%f', 1 );
      betaI  = np.float64(line[5]) # fscanf( fid, '%f', 1 );
      # fgetl( fid );

      # # if values read in copy over, otherwise use defaults
      # if (~isempty( alphaRtemp ) ); alphaR = alphaRtemp; end
      # if (~isempty( betaRtemp  ) ); betaR  = betaRtemp;  end
      # if (~isempty( rhoRtemp   ) ); rhoR   = rhoRtemp;   end
      # if (~isempty( alphaItemp ) ); alphaI = alphaItemp; end
      # if (~isempty( betaItemp  ) ); betaI  = betaItemp;  end

      print( '%8.2f    %8.2f    %8.2f    %8.2f    %8.4f    %8.4f \n' % ( ztmp, alphaR, betaR, rhoR, alphaI, betaI ))

      cp = crci( alphaR, alphaI, freq, AttenUnit )
      cs = crci( betaR,  betaI,  freq, AttenUnit )
      SSP['z'].append(   ztmp )   # add in to existing vector
      SSP['c'].append(   cp   )
      SSP['cs'].append(  cs   )
      SSP['rho'].append( rhoR )

      SSP['raw'][medium]['z'].append(      ztmp   )   # add in to existing vector
      SSP['raw'][medium]['alphaR'].append( alphaR )
      SSP['raw'][medium]['alphaI'].append( alphaI )
      SSP['raw'][medium]['betaR'].append(  betaR  )
      SSP['raw'][medium]['betaI'].append(  betaI  )
      SSP['raw'][medium]['rho'].append(    rhoR   )

      # check for end of this layer
      if ztmp == SSP['depth'][medium+1]:
         SSP['depth'][0] = SSP['z'][0]
         break
    #   end
    # end

    if SSP['N'][medium] == 0: #% calculate mesh automatically
      # choose a reference sound speed
      C = alphaR
      if ( betaR > 0.0 ): C = betaR #; end #% shear?

      deltaz = 0.05 * C / freq #;     #% default sampling: 20 points per wavelength

      SSP['N'][medium] = np.round( ( SSP['depth'][medium + 1] - SSP['depth'][medium] ) / deltaz )
      SSP['N'][medium] = np.max( [SSP['N'][medium], 10] ) #;     #% require a minimum of 10 points
    # end

    print( '    Number of pts = %i \n' % SSP['N'][medium] )

    # keep track of first and last acoustic medium
    if not any( [np.nan_to_num(cs)] ):   #% shear anywhere?
      if NFirstAcoustic == 0:
        NFirstAcoustic = medium
      # end
      NLastAcoustic  = medium
    # end

    # stuff for Bellhop
    if medium == 0:
      HV       = np.diff( SSP['z'] )#; #% layer thicknesses
      SSP['cz']   = np.diff( SSP['c'] ) / HV#; #% gradient of ssp (centered-difference approximation)
    # end
    # SSP['Npts'][medium] = ii
    SSP['Npts'].append(ii)
    if medium == 0: SSP['depth'][0] = SSP['z'][0] # end
  # end


  #%% lower halfspace
  # Extract option letters between the quotes
  Bdry['Bot']['Opt']   = list(fid.readline().split("'")[1].ljust(3))

  # convert the deprecated '*' option to '~'
  if Bdry['Bot']['Opt'][1] == '*' :
    Bdry['Bot']['Opt'][1] = '~'
  # end

  Bdry['Bot']['BC']    = Bdry['Bot']['Opt'][0]
  Bdry['Bot']['cp'], Bdry['Bot']['cs'], Bdry['Bot']['rho'], _, Bdry['Bot']['HS'] = topbot( fid, freq, Bdry['Bot']['BC'], AttenUnit )

  Bdry['Top']['depth'] = SSP['depth'][ 0 ]
  Bdry['Bot']['depth'] = SSP['depth'][ SSP['NMedia']]

  # Get rho, c just INSide the boundary (used later for reflection
  # coefficients)
  I = NFirstAcoustic
  Bdry['Top']['rhoIns'] = SSP['rho'][ I ]
  Bdry['Top']['cIns']   = SSP['c'][   I ]

  I = int(Loc[NLastAcoustic] + SSP['Npts'][NLastAcoustic])
  Bdry['Bot']['rhoIns'] = SSP['rho'][ I ]
  Bdry['Bot']['cIns']   = SSP['c'][   I ]

  return TitleEnv, freq, SSP, Bdry, fid


def readvector( fid ):
  '''
  Reads a row-vector

  This routine emulates a Fortran language capability that allows a '/'
  to be used to terminate input

  A user can type:
    5     ! Number of values
    0 1000 /
  as a shorthand for
    5
    0 250 500 750 1000
  Here the '/' terminates the reading and the code then creates 4 equally
  spaced values between 0 and 1000.
  However, one also has the option of using specific (non-equispaced
  values)
  '''

  Nx = int(fid.readline().split()[0])
  tline = fid.readline()

  print(tline)

  if '/' in tline:
    x = [np.float64(x) for x in tline.split('/')[0].split()]
    if Nx > 2:
      x = np.linspace(x[0],x[1],Nx)

  else:
    x = [np.float64(x) for x in tline.split('/')[0].split()]
    # np.fromfile(fid,count=Nx,dtype=np.float32)

  return x, Nx


def readszrz( fid ):
  '''
  Read source depths and receiver depths

  Variable 'Pos' is a dictionary:

    Pos['r']['z'] = vector of receiver depths
    Pos['Nrz']    = number of receiver depths
    Pos['s']['z'] = vector of source depths
    Pos['Nsz']    = number of source depths
  '''

  Pos = {'s':{},'r':{}}

  # %%
  # source depths
  print( '\n_______________________ \n' )

  Pos['s']['z'], Pos['Nsz'] = readvector( fid )

  print( '\nNumber of source depths   = %i \n' % (Pos['Nsz']) )
  print( '\nSource depths (m)\n' );

  if Pos['Nsz'] < 10:
    print(  Pos['s']['z'] )   # print all the depths
  else:
    print( '%8.2f ... %8.2f \n' % ( Pos['s']['z'][0], Pos['s']['z'][-1] ) ) #% print first, last depth

  if Pos['Nsz'] > 2:
    print( 'Producing source depths by interpolation between sz(1) and sz(2)' )

  # %%
  # receiver depths
  print( '\n_______________________ \n' )

  Pos['r']['z'], Pos['Nrz'] = readvector( fid )

  print( '\nNumber of receivers depths = %i \n' % ( Pos['Nrz'] ) )
  print( '\nReceiver depths (m)\n' )

  if Pos['Nrz'] < 10 :
     print( '%8.2f  \n' % ( Pos['r']['z'] ) )   #% print all the depths
  else:
     print( '%8.2f ... %8.2f \n' % ( Pos['r']['z'][0], Pos['r']['z'][-1] ) ) #% print first, last depth

  print( '  ' )

  if Pos['Nrz'] > 2:
    print( 'Producing receiver depths by interpolation between rd(1) and rd(2)' )

  print( '\n' )

  return Pos


def readsxsy( fid ):
  # Read source x and y coordinates
  print( '\n_______________________ \n' )

  # x coordinates
  sx, Nsx = readvector( fid )

  print( '\nNumber of source x coordinates = %i \n' % ( Nsx ) )
  print( '\nSource x coordinates (km) \n' )
  print( sx )
  print( '\n' )


  # y coordinates
  sy, Nsy = readvector( fid );

  print( '\nNumber of source y coordinates = %i \n' % ( Nsy ) )
  print( '\nSource y coordinates (km) \n' )
  print( sy )
  print( '\n' )

  sx = 1000.0 * sx;   # convert km to m
  sy = 1000.0 * sy;

  return sx, sy, Nsx, Nsy


def readr( fid ):
  # Read receiver ranges
  print( '\n_______________________ \n' )
  rr, Nrr = readvector( fid )

  print( '\nNumber of receiver ranges = %d \n' % ( Nrr ))
  print( '\nReceiver ranges (m) \n' )
  print( rr )
  print( '\n' )

  return rr


def readtheta( fid ):
  # Read receiver angles
  print( '\n_______________________ \n' )
  theta, Ntheta = readvector( fid )

  print( '\nNumber of receiver angles = %i \n' % ( Nrr ))
  print( '\nReceiver angles (degrees) \n' )
  print( theta )
  print( '\n' )

  return theta


def read_bell( fid, Bdry, freq, depthB, depthT, Rmax ):
  '''
  Read the rest of the environmental file
  This is the part containing control info specific to Bellhop
  sets:
  Beam['RunType']
  Beam['Nbeams']
  Beam['Ibeam'] (optionally)
  Beam['deltas']
  Beam['Box']
  Beam['Box']['r']
  '''

  c0   = 1500.0  # reference sound speed used to compute default step size

  Beam = {'Isingl':0,
          'Ibwin' :5,
          'rLoop' :0,
          'Nimage':3,
          }


  # *** Read run type ***
  # Extract option letters between the quotes
  Beam['RunType'] = list(fid.readline().split("'")[1].ljust(5).replace('a','A'))

  # disp( '    ' )
  print( '\n_______________________ \n' )

  runType0 = {'R':'Ray trace run',
              'E':'Eigenray trace run',
              'I':'Incoherent TL calculation',
              'S':'Semi-coherent TL calculation',
              'C':'Coherent TL calculation',
              'A':'Arrivals calculation',
              }

  runType1 = {'C':'Cartesian beams',
              'R':'Ray centered beams',
              'S':'Simple gaussian beams',
              'B':'Geometric gaussian beams',
              }


  if Beam['RunType'][0] in runType0.keys():
    print(runType0[Beam['RunType'][0]])
  else:
    fid.close()
    raise ValueError('Fatal Error: Unknown RunType selected')

  if Beam['RunType'][1] in runType1.keys():
    print(runType1[Beam['RunType'][1]])
  else:
    Beam['RunType'][1] = 'G'
    print('Geometric hat beams')

  Nbeams = int(fid.readline().split()[0])

  print( '\nNumber of beams = %i \n' % ( Nbeams ) )

  Beam['Nbeams'] = Nbeams

  if Nbeams == 0:
    Nbeams = np.max( np.ceil( 0.3 * 1000 * Rmax * freq / c0 ), 300 )   # automatically estimate NBeams to use

  if Bdry['Top']['Opt'][5] == 'I':
    Beam['Ibeam'] = int(fid.readline().split()[0])

  print('Beam take-off angles (degrees) \n')
  alpha = []

  while len(alpha)<Nbeams:
    [alpha.append(np.float64(x)) for x in fid.readline().split()]

  print(alpha)

  if Nbeams>2:
    alpha = np.linspace(alpha[0],alpha[1],Nbeams)

  Beam['alpha'] = alpha


  # *** Limits for tracing beams ***

  line = fid.readline().split()
  Beam['deltas'] = np.float64(line[0])
  Beam['Box.z']  = np.float64(line[1])
  Beam['Box.r']  = np.float64(line[2])

  print( '\nStep length,       deltas = %d m \n' % (Beam.deltas) )
  print( 'Maximum ray depth, zBox   = %d m \n' % (Beam.Box.z) )
  print( 'Maximum ray range, rBox   = %d km\n' % (Beam.Box.r) )

  # *** Automatic step size selection < 10 wavelengths

  if Beam['deltas'] == 0:
    Beam['deltas'] = (depthB - depthT)/10.0
    print( 'Default step length,     deltas = %d m \n' % Beam['deltas'] )


  # ****** Beam characteristics ******

  # note: curvature change can cause overflow in grazing case
  # suppress by setting BeamType(2:2) = 'Z'

  if Beam['RunType'][1] in ['G','B','S']:
    Beam['Type']   = list('MS')
    Beam['rLoop']  = 1.0
    Beam['epmult'] = 1.0
    Beam['Type'].append(Beam['RunType'][2])

    if Beam['Type'] == 'S':
      print('Beam shift in effect')
    else:
      print('No beam shift in effect')

  else:
    raise Exception('Selected options for beam type are not fully maintained!')
    ## There are actually several different types of Gaussian beam options (OPTION(2:2)) implemented in the code.
    ## Only the two described above are fully maintained.

    Beam['Type'] = list(fid.readline().split("'")[1])

    # Beam['epmult'] =

    # Beam.epmult   = fscanf( fid, '%f',  1 );
    # Beam.rLoop    = fscanf( fid, '%f',  1 );
    # fprintf( '\n\nType of beam = %s', Beam.Type(1:1) )

    # switch ( Beam.Type(2:2) )
        # case ( 'D' )
            # disp( 'Curvature doubling invoked' )
        # case ( 'Z' )
            # disp( 'Curvature zeroing invoked' )
        # case ( 'S' )
            # disp( 'Standard curvature condition' )
        # otherwise
            # fclose all;
            # error( 'Fatal Error: Unknown curvature condition' )
    # end

    # fprintf( 'Epsilon multiplier %d \n', Beam.epmult )
    # fprintf( 'Range for choosing beam width %d \n', Beam.rLoop )

    # %  ****** Images, windows ******
    # fgetl( fid );

    # Beam.Nimage = fscanf( fid, '%i', 1 );
    # Beam.Ibwin  = fscanf( fid, '%i', 1 );
    # disp( '  ' )
    # fprintf( 'Number of images, Nimage = %i \n', Beam.Nimage )
    # fprintf( 'Beam windowing parameter,  Ibwin = %i \n', Beam.Ibwin )

  # end

  runType3 = {'R':'Point source (cylindrical coordinates)',
              'X':'Line source (Cartesian coordinates)',
              }


  if Beam['RunType'][3] in runType3.keys():
    print(runType3[Beam['RunType'][3]])
  else:
    Beam['RunType'][3] = 'R'
    print('Point source (cylindrical coordinates)')


  return Beam


def topbot( fid, freq, BCType, AttenUnit ):
  '''
  Handles top and bottom boundary conditions

  Input:
    ENVFIL: Environmental file
    freq:   frequency
    BCType: Boundary condition type

  Output:
    Bdry.cp:    P-wave speed in halfspace
    Bdry.cs:    S-wave speed in halfspace
    Bdry.rho:   density in halfspace

    BumDen:  Bump density
    eta:     Principal radius 1
    xi:      Principal radius 2
  '''

  # *** Echo to PRTFIL user's choice of boundary condition ***

  BCTypes = {'S':'    Twersky SOFT BOSS scatter model',
             'H':'    Twersky HARD BOSS scatter model',
             'T':'    Twersky (amplitude only) SOFT BOSS scatter model',
             'I':'    Twersky (amplitude only) HARD BOSS scatter model',
             'V':'    VACUUM',
             'R':'    Perfectly RIGID',
             'A':'    ACOUSTO-ELASTIC half-space',
             'F':'    FILE used for reflection loss',
             'W':'    Writing an IRC file',
             'P':'    reading PRECALCULATED IRC',
             }

  if BCType in BCTypes.keys():
    print(BCTypes[BCType])
  else:
    fid.close()
    raise ValueError('Fatal error: Unknown boundary condition type')

  # ****** Read in BC parameters depending on particular choice ******

  cp  = 0.0
  cs  = 0.0
  rho = 0.0

  ice = {}
  ice['BumDen'] = 0.0
  ice['eta']    = 0.0
  ice['xi']     = 0.0

  HS = {}

  # *** Twersky ice model parameters ***

  if BCType in ['S', 'H', 'T', 'I' ]:
    line = fid.readline().split()

    ice['BumDen'] = np.float64(line[0])
    ice['eta']    = np.float64(line[1])
    ice['xi']     = np.float64(line[2])

    print( '\nTwersky ice model parameters: \n' )
    print( ' Bumden = %d  Eta = %d  Xi = %d \n' % (ice['BumDen'], ice['eta'], ice['xi']) )

  # *** Half-space properties ***

  if BCType == 'A' :
    line = fid.readline().split('/')[0].split()

    if len(line)<6:
      for ii in range(len(line),6):
        line.append(None)

    ztmp   = np.float64(line[0])
    alphaR = np.float64(line[1])
    betaR  = np.float64(line[2])
    rhoR   = np.float64(line[3])
    alphaI = np.float64(line[4])
    betaI  = np.float64(line[5])
    # fgetl( fid );
    # if values read in copy over, otherwise use defaults
    # if not alphaRtemp == None: alphaR = alphaRtemp
    # if not betaRtemp  == None: betaR  = betaRtemp
    # if not rhoRtemp   == None: rhoR   = rhoRtemp
    # if not alphaItemp == None: alphaI = alphaItemp
    # if not betaItemp  == None: betaI  = betaItemp

    print( '%8.2f    %8.2f    %8.2f    %8.2f    %8.4f    %8.4f \n' % (ztmp, alphaR, betaR, rhoR, alphaI, betaI) )

    cp  = crci( alphaR, alphaI, freq, AttenUnit )
    cs  = crci( betaR,  betaI,  freq, AttenUnit )
    rho = rhoR

    # raw values in user units
    if not alphaR == None: HS['alphaR'] = alphaR
    if not betaR  == None: HS['alphaI'] = alphaI
    if not rhoR   == None: HS['betaR']  = betaR
    if not alphaI == None: HS['betaI']  = betaI
    if not betaI  == None: HS['rho']    = rhoR


  return cp, cs, rho, ice, HS


def crci(c, alpha, freq, AttenUnit):
  '''
  Convert real wave speed and attenuation to a single complex wave speed

  5 cases:
  N for Nepers/meter
  M for dB/meter      (M for Meters)
  F for dB/m-kHZ      (F for frequency dependent)
  W for dB/wavelength (W for Wavelength)
  Q for Q

  T for Thorpe
  '''

  omega = 2.0 * np.pi * freq

  # *** Convert to Nepers/m ***

  alphaT = 0.0

  if AttenUnit[0]=='N':
    alphaT = alpha
  elif AttenUnit[0]=='M':
    alphaT = alpha / 8.6858896
  elif AttenUnit[0]=='F':
    alphaT = alpha * freq / 8685.8896
  elif AttenUnit[0]=='W':
    if not c == 0.0 :
      alphaT = alpha * freq / ( 8.6858896 * c )
  elif AttenUnit[0]=='Q':
    if not (c * alpha) == 0.0:
         alphaT = omega / ( 2.0 * c * alpha )


  if AttenUnit[1]=='T':
    # Thorp
    f2     = ( freq / 1000.0 )**2

    # Original Thorp (1967) formula
    #    alphaT = 40.0 * f2 / ( 4100.0 + f2 ) + 0.1 * f2 / ( 1.0 + f2 );
    #    alphaT = alphaT / 914.4;     % dB / m
    #    alphaT = alphaT / 8.6858896; % Nepers / m

    # Updated formula from JKPS Eq. 1.34
    Thorp  = 3.3e-3 + 0.11 * f2 / ( 1.0 + f2 ) + 44.0 * f2 / ( 4100.0 + f2 ) + 3e-4 * f2   # dB/km
    Thorp  = Thorp / 8685.8896 # Nepers / m
    alphaT = alphaT + Thorp

  elif AttenUnit[1]=='F':
    # Francois-Garrison

    T  = 20 # need to set these 4 values
    S  = 35
    pH = 8
    z  = 0
    FG     = franc_garr( freq / 1000, T, S, pH, z )   # dB/km
    FG     = FG / 8685.8896 # Nepers / m
    alphaT = alphaT + FG


  #     *** Convert Nepers/m to equivalent imaginary sound speed ***

  alphaT = alphaT * c**2 / omega
  crci   = c + 1j * alphaT

  return crci

#