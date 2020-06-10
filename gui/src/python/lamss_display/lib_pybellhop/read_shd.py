#!/usr/bin/env python3

'''
Reader for Bellhop SHD (TL surface) files
'''

import numpy as np
import os.path
from scipy.io import loadmat

# import struct

import logging
logging.basicConfig(level=logging.DEBUG,
    format='%(asctime)s | %(levelname)s:'
    ' %(name)s.%(funcName)s = %(message)s',
    )
logger = logging.getLogger('tests')
logger.level = logging.DEBUG


# ===========================================
# === Read Bellhop Shade (SHD) File : All ===

def read_shd( *args ):
  '''
  Takes a Bellhop-generated SHD file and attempts to
  determine the correct reader function (ASCII or BIN)
  to call.
  '''

  filename = args[0]

  if len(args)==2:
    freq = args[1]
  else:
    freq = np.nan

  if len(args)>=3:
    xs = args[1]
    ys = args[2]
  else:
    xs = np.nan
    ys = np.nan

  PlotType = []

  (name, ext)=os.path.splitext(os.path.split(filename)[1])

  if ext=='.mat':
    (_, ext2)=os.path.splitext(name)

    if ext2=='.shd':
      FileType = 'shdmat'
    elif ext2=='.grn':
      FileType = 'grnmat'

  else:
    if filename=='ASCFIL':
      FileType = 'asc'
    elif filename=='SHDFIL':
      FileType = 'shd'
    elif filename=='tl.grid':
      FileType = 'RAM'
    else:
      endchar = len(filename)
      if endchar>=4:
        FileType = filename[-3:].lower()
  #
  if FileType in ['shd','grn']:
    if len(args)==1:
      shd_dict = read_shd_bin( filename )
    elif len(args)==2:
      shd_dict = read_shd_bin( filename, freq )
    elif len(args)==3:
      shd_dict = read_shd_bin( filename, xs, ys )

  elif FileType=='shdmat':
    shd_dict = loadmat( filename )

    Pos = shd_dict['Pos']

    if not xs == np.nan:
      xdiff = np.abs(Pos['s']['x'] - xs * 1000)
      idxX = np.argmin(xdiff)

      ydiff = np.abs(Pos['s']['y'] - ys * 1000)
      idxY = np.argmin(ydiff)

      pressureT = shd_dict['pressure'][idxX,idxY,:,:,:,:]
      shd_dict['pressure'] = np.reshape(pressureT,(Pos['Nsz'], Pos['Nrz'], Pos['Ntheta'], Pos['Nrr']))

    if not freq == np.nan:
      freqdiff = np.abs(shd_dict['freqVec']-freq)
      ifreq = np.argmin(freqdiff)
      shd_dict['pressure'] = shd_dict['pressure'][ifreq,1,:,:]

  elif FileType == 'asc':
    shd_dict = read_shd_asc( filename )

  elif FileType == 'grnmat':
    shd_dict = loadmat( filename )
    shd_dict['Pos']['r']['range'] = shd_dict['Pos']['r']['range'].T

  # elif FileType == 'RAM':
  #     PlotTitle, PlotType, freqVec, atten, Pos, pressure = read_ram_tlgrid

  else:
    logger.error('Unrecognized file extension')
    shd_dict = None

  return shd_dict



# =============================================
# === Read Bellhop Shade (SHD) File : ASCII ===

def read_shd_asc( filename ):
  '''
  Reads a Bellhop-generated SHD file (ASCII)
  '''

  try:
    with open(filename,'r') as ff:
      shd_dict = {}

      shd_dict['PlotTitle'] = ff.readline()
      shd_dict['PlotType']  = ff.readline()

      aa = ff.readline().split()

      freq     = float(aa[0])
      Ntheta    = int(aa[1])
      Nsd       = int(aa[2])
      Nrd       = int(aa[3])
      Nrr       = int(aa[4])

      shd_dict['atten']       = float(aa[5])
      shd_dict['freqVec']     = freq

      Pos = {'theta':[],'s':{'depth':[]},'r':{'range':[],'depth':[]}}

      while len(Pos['theta'])<Ntheta:
        [Pos['theta'].append(float(x)) for x in ff.readline().split()]

      while len(Pos['s']['depth'])<Nsd:
        [Pos['s']['depth'].append(float(x)) for x in ff.readline().split()]

      while len(Pos['r']['depth'])<Nrd:
        [Pos['r']['depth'].append(float(x)) for x in ff.readline().split()]

      while len(Pos['r']['range'])<Nrr:
        [Pos['r']['range'].append(float(x)) for x in ff.readline().split()]

      temp1 = []

      for ird in range(Nrd):
        temp1.append([])
        while len(temp1[ird])<2*Nrr:
          [temp1[ird].append(float(x)) for x in ff.readline().split()]

      temp1 = np.array(temp1)

      pressure = temp1[:,0::2] + 1j*temp1[:,1::2]


      shd_dict['Pos']         = Pos
      shd_dict['pressure']    = pressure

  except:
    logger.error('Could not process file '+filename+'; make sure file exists and is properly formatted')

    shd_dict = None

  return shd_dict



# =============================================
# === Read Bellhop Shade (SHD) File : ASCII ===

def read_shd_bin( *args ):
  '''
  Reads a Bellhop-generated SHD file (ASCII)
  '''

  filename = args[0]

  if len(args)==2:
    freq = args[1]
  else:
    freq = np.nan

  if len(args)>=3:
    xs = args[1]
    ys = args[2]
  else:
    xs = np.nan
    ys = np.nan

  try:
  # if True:
    with open(filename,'rb') as ff:

      # Preallocate dictionaries
      shd_dict  = {}
      Pos = {'theta':[],'s':{'depth':[]},'r':{'range':[],'depth':[]}}

      # First record : record length, title
      recl   = np.fromfile(ff,count=1,dtype=np.int32)[0] # record length in bytes will be 4*recl
      shd_dict['PlotTitle'] = ff.read( 80 ).decode('ascii')


      # ===========================
      ff.seek( 4 * recl, 0 )                            # reposition to end of first record
      PlotType = ff.read( 10 ).decode('ascii')
      shd_dict['PlotType']  = PlotType

      ff.seek( 2 * 4 * recl, 0 )                        # reposition to end of second record
      Nfreq  = np.fromfile(ff,count=1,dtype=np.int32)[0]
      Ntheta = np.fromfile(ff,count=1,dtype=np.int32)[0]

      Nsx    = np.fromfile(ff,count=1,dtype=np.int32)[0]
      Nsy    = np.fromfile(ff,count=1,dtype=np.int32)[0]
      Nsz    = np.fromfile(ff,count=1,dtype=np.int32)[0]

      Nrz    = np.fromfile(ff,count=1,dtype=np.int32)[0]
      Nrr    = np.fromfile(ff,count=1,dtype=np.int32)[0]

      shd_dict['atten']     = np.fromfile(ff,count=1,dtype=np.int32)[0]


      # ===========================
      ff.seek( 3 * 4 * recl, 0 )                        # reposition to end of record 3
      shd_dict['freqVec']   = np.fromfile(ff,count=Nfreq,dtype=np.float64)

      ff.seek( 4 * 4 * recl, 0 )                        # reposition to end of record 4
      Pos['theta']   = np.fromfile(ff,count=Ntheta,dtype=np.float32)


      # ===========================
      if not PlotType[0:2] == 'TL':

        ff.seek( 5 * 4 * recl, 0 )                      # reposition to end of record 5
        Pos['s']['x']   = np.fromfile(ff,count=Nsx,dtype=np.float32)

        ff.seek( 6 * 4 * recl, 0 )                      # reposition to end of record 6
        Pos['s']['y']   = np.fromfile(ff,count=Nsy,dtype=np.float32)


      else:   # compressed format for TL from FIELD3D

        ff.seek( 5 * 4 * recl, 0 )                      # reposition to end of record 5
        Pos['s']['x']   = np.fromfile(ff,count=2,dtype=np.float32)
        Pos['s']['x']   = np.linspace(Pos['s']['x'][0],Pos['s']['x'][-1],Nsx)

        ff.seek( 6 * 4 * recl, 0 )                      # reposition to end of record 6
        Pos['s']['y']   = np.fromfile(ff,count=2,dtype=np.float32)
        Pos['s']['y']   = np.linspace(Pos['s']['y'][0],Pos['s']['y'][-1],Nsy)

      # end sx,sy unpacking
      # ===========================


      ff.seek( 7 * 4 * recl, 0 )                      # reposition to end of record 7
      Pos['s']['z']     = np.fromfile(ff,count=Nsz,dtype=np.float32)

      ff.seek( 8 * 4 * recl, 0 )                      # reposition to end of record 8
      Pos['r']['z']     = np.fromfile(ff,count=Nrz,dtype=np.float32)

      ff.seek( 9 * 4 * recl, 0 )                      # reposition to end of record 9
      Pos['r']['range'] = np.fromfile(ff,count=Nrr,dtype=np.float32)


      # ================================================================
      # Each record holds data from one source depth/receiver depth pair

      if PlotType=='rectilin  ':
        pressure = np.zeros(( Ntheta, Nsz, Nrz, Nrr ),dtype=np.complex)
        Nrcvrs_per_range = Nrz

      elif PlotType=='irregular ':
        pressure = np.zeros(( Ntheta, Nsz,   1, Nrr ),dtype=np.complex)
        Nrcvrs_per_range = 1

      else:
        pressure = np.zeros(( Ntheta, Nsz, Nrz, Nrr ),dtype=np.complex)
        Nrcvrs_per_range = Nrz

      # ================================================================

      if xs == np.nan: # Just read the first xs, ys, but all theta, sz, and rz
        # get the index of the frequency if one was selected
        ifreq = 0
        if 'freq' in locals():
          freqdiff = np.abs( freqVec - freq )
          ifreq = np.argmin( freqdiff )
        # end

        for itheta in range( Ntheta ):
          for isz in range( Nsz ):
            logger.info('Reading data for source at depth %d of %d' % (isz+1, Nsz))

            for irz in range( Nrcvrs_per_range ):
              recnum = (10 + ( ifreq  ) * Ntheta * Nsz * Nrcvrs_per_range +
                             ( itheta )          * Nsz * Nrcvrs_per_range +
                             ( isz    )                * Nrcvrs_per_range +
                             ( irz    ))
              #
              try:
                ff.seek( recnum * 4 * recl, 0 ) # Move to end of previous record
              except:
                logger.error('Seek to specified record failed in read_shd_bin')
                return None

              temp = np.fromfile(ff,count=2*Nrr,dtype=np.float32) # Read complex data
              pressure[itheta, isz, irz, :] = temp[0::2] + 1j*temp[1::2]
              # Transmission loss matrix indexed by  theta x sd x rd x rr
            # end for irz
          # end for isz
        # end for itheta

      else: # read for a source at the desired x, y, z.

        xdiff = np.abs( Pos['s']['x'] - xs * 1000. )
        idxX  = np.argmin( xdiff )
        ydiff = np.abs( Pos['s']['y'] - xs * 1000. )
        idxY  = np.argmin( ydiff )

        # show the source x, y that was found to be closest
        # [ Pos.s.x( idxX ) Pos.s.y( idxY ) ]

        for itheta in range( Ntheta ):
          for isz in range( Nsz ):
            logger.info('Reading data for source at depth %d of %d' % (isz+1, Nsz))

            for irz in range( Nrcvrs_per_range ):
              recnum = (10 + ( idxX   ) * Nsy * Ntheta * Nsz * Nrcvrs_per_range +
                             ( idxY   )       * Ntheta * Nsz * Nrcvrs_per_range +
                             ( itheta )                * Nsz * Nrcvrs_per_range +
                             ( isz    )                      * Nrcvrs_per_range + 
                             ( irz    ))
              #
              try:
                ff.seek( recnum * 4 * recl, 0 ) # Move to end of previous record
              except:
                logger.error('Seek to specified record failed in read_shd_bin')
                return None

              temp = np.fromfile(ff,count=2*Nrr,dtype=np.float32) # Read complex data
              pressure[itheta, isz, irz, :] = temp[0::2] + 1j*temp[1::2]
              # Transmission loss matrix indexed by  theta x sd x rd x rr
            # end for irz
          # end for isz
        # end for itheta

      shd_dict['Pos']       = Pos
      shd_dict['pressure']  = pressure

    # end with open(ff)

  except:
    logger.error('Could not process file '+filename+'; make sure file exists and is properly formatted')
    return None

  return shd_dict
