#!/usr/bin/env python3

'''
Reader for Bellhop ARR (arrival) files
'''


# ===============================================
# === Read Bellhop Arrival (ARR) File : ASCII ===

def read_arrivals_asc( ARRFile ):
    '''
    Reads a Bellhop-generated ARR file

    Returns 3 separate data containers:


    1)  Arr is a numpy array which contains the arrival structure, 
        organized by coordinates:

        a) receiver range
        b) receiver depth
        c) angle
        d) source depth

        Each entry contains a dictionary with:

        * Narr          : number of arrivals recorded
        * A             : amplitude
        * delay         : travel time
        * SrcDeclAngle  : source angle
        * SrcAzimAngle  : source angle
        * RcvrDeclAngle : receiver angle
        * RcvrAzimAngle : receiver angle
        * NumTopBnc     : number of top bounces
        * NumBotBnc     : number of bottom bounces


    2)  Pos is a dictionary with the coordinate values for
        the Arr[] indexing grid:

        2D Case :
            * Pos['s']['z'] : source depths

            * Pos['r']['r'] : receiver ranges
            * Pos['r']['z'] : receiver depths

        3D Case :
            * Pos['s']['x']     : source coordinates, x-axis
            * Pos['s']['y']     : source coordinates, y-axis
            * Pos['s']['z']     : source depths

            * Pos['r']['r']     : receiver ranges
            * Pos['r']['z']     : receiver depths
            * Pos['r']['theta'] : receiver coordinates, angle


    3) Freq is the frequency used by bellhop to generate this ARR file
    '''

    # local import, to avoid at_pylib.np ??
    import numpy as np
    from copy import deepcopy

    
    # Read the ASCII format arrivals data file written by BELLHOP or BELLHOP3D
    # 
    # Usage: [ Arr, Pos ] = read_arrivals_asc( ARRFile );
    # 
    # Arr is a structure array containing all the arrivals information
    # Pos is a structure containing the positions of source and receivers
    # 
    # ARRFile is the name of the ASCII format Arrivals File
    # 
    # mbp Sep 1996
    # jcp Jul 2018    
    # 
    # Translated from MATLAB to Python : Oscar Viquez, OCT-2019
       
    try:
        # Open the file :
        with open(ARRFile,'r') as fid:
            # read the 2D/3D flag to determine the file format :
            flag = fid.readline().strip('\n').split()[0]

            # proceed accordingly for the Bellhop 2D vs 3D format
            if flag=="'2D'":
                
                # Define template dictionaries
                Arr_dict = {'Narr'          : np.int16(0),
                            'A'             : np.array([1.0j],dtype=np.complex64),
                            'delay'         : np.array([1.0j],dtype=np.complex64),
                            'SrcDeclAngle'  : np.array([0],dtype=np.float32),
                            'RcvrDeclAngle' : np.array([0],dtype=np.float32),
                            'NumTopBnc'     : np.array([0],dtype=np.int16),
                            'NumBotBnc'     : np.array([0],dtype=np.int16)
                           }

                Pos = {'s' : {'z':0.0},
                       'r' : {'z':0.0,'range':0.0}
                      }
                
                
                # Acoustic frequency :
                freq        = np.array(fid.readline().split(),dtype=float)
                
                # Source depths :
                line              = np.array(fid.readline().split(),dtype=float)
                Nsz               = int(line[0])
                Pos['s']['z']     = line[1:]
                
                # Receiver depths :
                line              = np.array(fid.readline().split(),dtype=float)
                Nrz               = int(line[0])
                Pos['r']['z']     = line[1:]
                
                # Receiver ranges :
                line              = np.array(fid.readline().split(),dtype=float)
                Nrr               = int(line[0])
                Pos['r']['range'] = line[1:]
                
                
                # Pre-allocate memory for the Arr arrivals structure array :
                # => Use temp buffer for real entries, shallow copy to init for blanks :
                Arr_tmp = deepcopy(Arr_dict) # Arr_tmp is init identical to Arr_dict, but unique in memory space
                Arr = np.array(Nrr*[Nrz*[Nsz*[Arr_dict]]]) # all initialized with shallow copy
                
                # Begin looping :
                for isd in range(Nsz):
                    
                    Narrmx2 = int(fid.readline().split()[0])
                    
                    for irz in range(Nrz):
                        for irr in range(Nrr):

                            # read the number of arrivals at this receiver
                            Narr = int(fid.readline().split()[0])                            
                            Arr_tmp['Narr'] = np.int16( Narr )

                            # read and store all the arrivals, if there are any
                            if Narr > 0:
                                
                                da = []
                                for ii in range(Narr):
                                    da.append(np.array(fid.readline().split(),dtype=float))
                                da = np.array(da).T

                                Arr_tmp['A']             = (da[0,:] * 
                                                            np.exp( 1.0j * da[1,:] * np.pi / 180.0 )
                                                            ).astype(np.complex64)

                                Arr_tmp['delay']         = (da[2,:] * 
                                                            np.exp( 1.0j * da[3,:] * np.pi / 180.0 )
                                                            ).astype(np.complex64)

                                Arr_tmp['SrcDeclAngle']  = da[4,:].astype(np.float32)
                                Arr_tmp['RcvrDeclAngle'] = da[5,:].astype(np.float32)
                                Arr_tmp['NumTopBnc']     = da[6,:].astype(np.int16)
                                Arr_tmp['NumBotBnc']     = da[7,:].astype(np.int16)
                                
                                # Assign deep copy (unique entry) to indexed Arr :                            
                                Arr[ irr, irz, isd ] = deepcopy(Arr_tmp)
                                
                # === END 2D ===
                
            elif flag=="'3D'":
                
                # Define template dictionaries
                Arr_dict = {'Narr'          : np.int16(0),
                            'A'             : np.array([1.0j],dtype=np.complex64),
                            'delay'         : np.array([1.0j],dtype=np.complex64),
                            'SrcDeclAngle'  : np.array([0],dtype=np.float32),
                            'SrcAzimAngle'  : np.array([0],dtype=np.float32),
                            'RcvrDeclAngle' : np.array([0],dtype=np.float32),
                            'RcvrAzimAngle' : np.array([0],dtype=np.float32),
                            'NumTopBnc'     : np.array([0],dtype=np.int16),
                            'NumBotBnc'     : np.array([0],dtype=np.int16)
                           }

                Pos = {'s' : {'x':0.0,'y':0.0,'z':0.0},
                       'r' : {'z':0.0,'r':0.0,'theta':0.0}
                      }
                
                
                # Acoustic frequency :
                freq        = np.array(fid.readline().split(),dtype=float)
                
                # SOURCE(S) :
                # Source x-coordinates :
                line              = np.array(fid.readline().split(),dtype=float)
                Nsx               = int(line[0])
                Pos['s']['x']     = line[1:]

                # Source y-coordinates :
                line              = np.array(fid.readline().split(),dtype=float)
                Nsy               = int(line[0])
                Pos['s']['y']     = line[1:]

                # Source z-coordinates :
                line              = np.array(fid.readline().split(),dtype=float)
                Nsz               = int(line[0])
                Pos['s']['z']     = line[1:]

                # RECEIVER(S) :
                # Receiver depths :
                line              = np.array(fid.readline().split(),dtype=float)
                Nrz               = int(line[0])
                Pos['r']['z']     = line[1:]
                
                # Receiver ranges :
                line              = np.array(fid.readline().split(),dtype=float)
                Nrr               = int(line[0])
                Pos['r']['r']     = line[1:]

                # Receiver bearings :
                line              = np.array(fid.readline().split(),dtype=float)
                Nrtheta           = int(line[0])
                Pos['r']['theta'] = line[1:]
                
                
                # Pre-allocate memory for the Arr arrivals structure array :
                # => Use temp buffer for real entries, shallow copy to init for blanks :
                Arr_tmp = deepcopy(Arr_dict) # Arr_tmp is init identical to Arr_dict, but unique in memory space
                Arr = np.array(Nrr*[Nrz*[Nrtheta*[Nsz*[Arr_dict]]]]) # all initialized with shallow copy
                
                # Begin looping :
                for isd in range(Nsz):
                    
                    Narrmx2 = int(fid.readline().split()[0])
                    
                    for irtheta in range(Nrtheta):
                        for irz in range(Nrz):
                            for irr in range(Nrr):

                                # read the number of arrivals at this receiver
                                Narr = int(fid.readline().split()[0])                            
                                Arr_tmp['Narr'] = np.int16( Narr )

                                # read and store all the arrivals, if there are any
                                if Narr > 0:

                                    da = []
                                    for ii in range(Narr):
                                        da.append(np.array(fid.readline().split(),dtype=float))
                                    da = np.array(da).T

                                    Arr_tmp['A']             = (da[0,:] * 
                                                                np.exp( 1.0j * da[1,:] * np.pi / 180.0 )
                                                                ).astype(np.complex64)

                                    Arr_tmp['delay']         = (da[2,:] * 
                                                                np.exp( 1.0j * da[3,:] * np.pi / 180.0 )
                                                                ).astype(np.complex64)

                                    Arr_tmp['SrcDeclAngle']  = da[4,:].astype(np.float32)
                                    Arr_tmp['SrcAzimAngle']  = da[5,:].astype(np.float32)
                                    Arr_tmp['RcvrDeclAngle'] = da[6,:].astype(np.float32)
                                    Arr_tmp['RcvrAzimAngle'] = da[7,:].astype(np.float32)
                                    Arr_tmp['NumTopBnc']     = da[8,:].astype(np.int16)
                                    Arr_tmp['NumBotBnc']     = da[9,:].astype(np.int16)

                                    # Assign deep copy (unique entry) to indexed Arr :                            
                                    Arr[ irr, irz, irtheta, isd ] = deepcopy(Arr_tmp)
                                
                # === END 3D ===
                
            else:
                # May be erroneously reading a BINARY format arrivals file
                print('ERROR: '+ARRFile+' not an ASCII format Arrivals file?')
                return None,None,None
                
        # END ARRFile LOOP
        
        return Arr,Pos,freq
        
    except IOError:
        print('Could not read file: '+ARRFile)
        print('=> Arrivals file cannot be opened!')
        return None,None
        
# END OF : read_arrivals_asc
