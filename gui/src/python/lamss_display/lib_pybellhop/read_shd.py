#!/usr/bin/env python3

'''
Reader for Bellhop SHD (TL surface) files
'''

import numpy as np
import os.path
from scipy.io import loadmat

import logging
logging.basicConfig(level=logging.DEBUG,
    format='%(asctime)s | %(levelname)s:'
    ' %(name)s.%(funcName)s = %(message)s',
    )
logger = logging.getLogger('tests')
logger.level = logging.DEBUG


def read_shd( *args ):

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




def read_shd_asc( filename ):
  '''
  Reads a Bellhop-generated SHD file
  '''

  try:
    with open(filename,'r') as ff:
      ss = {}

      ss['PlotTitle'] = ff.readline()
      ss['PlotType']  = ff.readline()

      aa = ff.readline().split()

      freq     = float(aa[0])
      Ntheta    = int(aa[1])
      Nsd       = int(aa[2])
      Nrd       = int(aa[3])
      Nrr       = int(aa[4])
      atten     = float(aa[5])

      ss['freqVec']     = freq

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

      ss['atten'] = atten
      ss['Pos'] = Pos
      ss['pressure'] = pressure

  except:
    logger.error('Could not process file '+filename+'; make sure file exists and is properly formatted')

    ss = None

  return ss
