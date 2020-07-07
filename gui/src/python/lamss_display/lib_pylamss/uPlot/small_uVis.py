#/usr/bin/env python3

# import pymoos
# import os
import numpy as np
# import glob
# import yaml
import time
import logging
logger = logging.getLogger(__name__)

from bokeh.plotting import figure, gridplot
# from bokeh.layouts import row
from bokeh.embed import json_item
from bokeh.models import LinearColorMapper, ColorBar, Label, DatetimeTickFormatter, Div

from lib_pylamss.nav_log_tools import read_node_report_to_dict, read_lamssPB_to_dict
import lib_pybellhop as pbel

from .uPlot import uPlot
from .Ansi import Ansi as ansi


class SmalluVis(uPlot):
  '''
  TLossDiplay is a child class of uPlot
  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):

    ## 1) Define custom defaults for uPlot's attributes
    self.name = 'small_uVis'

    self.cfg = {'directory' : '.',
                'vname'   : 'unknown',

                'x_opbox' : [],
                'y_opbox' : [],

                'tgt_box_x' : [],
                'tgt_box_y' : [],

                'hist_length' : 100,
                'target_id'   : 'small_uvis_1'}

    self.vars_to_reg = ['MOOS_TIME',
                        'LOGGER_DIRECTORY',

                        'NODE_REPORT', # <<< NEW
                        'SOUND_SPEED', # <<< REPLACE WITH CTD_SOUND_VELOCITY?
                        'BATHY_Z',

                        'AEL_HEADING',

                        'ARRAY_Z',
                        'ARRAY_X',
                        'ARRAY_Y',

                        'CABLE_SHAPE_Z',
                        'CABLE_SHAPE_X',
                        'CABLE_SHAPE_Y',
                        ]

                        # 'NAV_X',
                        # 'NAV_Y',
                        # 'NAV_DEPTH',
                        # 'NAV_HEADING',

                        # 'TARGET_XPOS',
                        # 'TARGET_YPOS',
                        # 'TARGET_X',
                        # 'TARGET_Y',
                        # 'TARGET_HEADING',
                        # 'TARGET_SPEED',

                        # 'MISSION_STATE',
                        # 'TRACKING_MODE',

                        # 'BEARING_STAT',
                        # 'BEAM_ANGLES',
                        # 'BEAM_DATA',
                        # ]


                        # 'SUB_INDEX',

                        # 'TRACK_REPORT',
                        # 'TRACK_PREDICT_X',
                        # 'TRACK_PREDICT_Y',

                        # 'TOW_POS_X',
                        # 'TOW_POS_Y',
                        # 'TOW_POS_Z',

                        # 'NODESTAR_TRACK_STAT',
                        # 'ANGULAR_STEERING_PARAMETERS',

                        # 'CC_X',
                        # 'CC_Y',
                        # 'CC_LEFT_X',
                        # 'CC_LEFT_Y',
                        # 'CC_RIGHT_X',
                        # 'CC_RIGHT_Y',
                        # 'RIGHT_PREDICT_X',
                        # 'RIGHT_PREDICT_Y',
                        # 'LEFT_PREDICT_X',
                        # 'LEFT_PREDICT_Y',
                        # ]

    ## 2) Run uPlot's initialization, load general defaults
    super().__init__(*args,**kwargs)

    ## 3) Define local defaults

    self.moos_time = 0

    self.node_reports = []
    self.sound_speed  = {'c':[],'depth':[]}
    self.bathy        = {'x':[],'y':[],'depth':[]}
    self.ael_heading  = 0
    self.array        = {'x':[],'y':[],'z':[]}
    self.cable_shape  = {'x':[],'y':[],'z':[]}

    for box_it in ['x_opbox','y_opbox','tgt_box_x','tgt_box_y']:
      if type(self.cfg[box_it])==str:
        self.cfg[box_it] = [np.float64(x) for x in self.cfg[box_it].split(',') if not x=='']

    # self.beam_angles  = []
    # self.beam_cfg     = {'min_rel_angle': -180,
    #                      'max_rel_angle':  180,
    #                      'bearing_label': 'theta',
    #                      'elevation'    : False}


    ## 4) Process additional argument-accessible values
    # switch args
    # if 'replay' in args:
    #   self.iterate = self.run_replay

    # keyword args
    # for arg in list(kwargs.keys()):
    # if 'dir' in kwargs.keys():
    #   self.cfg['directory'] = kwargs['dir']
    #   self.cfg.pop('dir')



    self.log_config()


  # ==================================================
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, per behavior described
    in uPlot.handle_iterate()
    '''

    # Check if new BTR data available for plotting
    if self.got_btr:

      return self.make_plots()


  # ==================================================
  # ==================================================
  def handle_mail(self,msg):
    '''
    Update current configuration and system state (time, etc)
    from MOOS messages
    '''

    if msg.is_name('MOOS_TIME'):
      self.moos_time = msg.double()


    elif msg.is_name('LOGGER_DIRECTORY'):
      self.cfg['logger_directory'] = msg.string()


    elif msg.is_name('NODE_REPORT'):
      try:
        s = read_node_report_to_dict(msg.string(),is_log=False)
      except:
        logger.error('Failed to process NODE_REPORT')

      # Node report reader pads with zeros; check that not all values are zero:
      # if all([len(s[key])==1 for key in ['x','y','lat','lon','depth']]):
      if any([not s[key]==0 for key in ['x','y','lat','lon','depth']]):
        if s['name']==self.cfg['vname'] and s['time']>self.node_reports[-1]['time']:
          self.node_reports.append(s)
          self.node_reports = self.node_reports[-self.cfg['hist_length']:]


    elif msg.is_name('SOUND_SPEED'):
      if len(self.node_reports)>0:
        self.sound_speed['c'].append(msg.double())
        self.sound_speed['depth'].append(self.node_reports[-1]['depth'])

        self.sound_speed['c']     = self.sound_speed['c'][-self.cfg['hist_length']:]
        self.sound_speed['depth'] = self.sound_speed['depth'][-self.cfg['hist_length']:]


    elif msg.is_name('BATHY_Z'):
      if len(self.node_reports)>0:
        self.bathy['x'].append(self.node_reports[-1]['x']/1000)
        self.bathy['y'].append(self.node_reports[-1]['y']/1000)
        self.bathy['depth'].append(msg.double())

        self.bathy['x']     = self.bathy['x'][-self.cfg['hist_length']:]
        self.bathy['y']     = self.bathy['y'][-self.cfg['hist_length']:]
        self.bathy['depth'] = self.bathy['depth'][-self.cfg['hist_length']:]


    elif msg.is_name('AEL_HEADING'):
      self.ael_heading = msg.double()


    elif msg.is_name('ARRAY_X'):
      self.array['x'] = [np.float64(x)/1000 for x in msg.string().split(',')]
    elif msg.is_name('ARRAY_Y'):
      self.array['y'] = [np.float64(x)/1000 for x in msg.string().split(',')]
    elif msg.is_name('ARRAY_Z'):
      self.array['depth'] = [-np.float64(x) for x in msg.string().split(',')]

    # CABLE_SHAPE_* stores 'weird point' in last entry; drop from buffer
    elif msg.is_name('CABLE_SHAPE_X'):
      self.cable_shape['x'] = [np.float64(x)/1000 for x in msg.string().split(',')][:-1]
    elif msg.is_name('CABLE_SHAPE_Y'):
      self.cable_shape['y'] = [np.float64(x)/1000 for x in msg.string().split(',')][:-1]
    elif msg.is_name('CABLE_SHAPE_Z'):
      self.cable_shape['depth'] = [-np.float64(x) for x in msg.string().split(',')][:-1]


    # elif msg.is_name('TARGET_XPOS'):
    # elif msg.is_name('TARGET_YPOS'):
    # elif msg.is_name('TARGET_X'):
    # elif msg.is_name('TARGET_Y'):
    # elif msg.is_name('TARGET_HEADING'):
    # elif msg.is_name('TARGET_SPEED'):

    # elif msg.is_name('MISSION_STATE'):
    # elif msg.is_name('TRACKING_MODE'):


    # elif msg.is_name('BEARING_STAT'):
    #   s = {x[0]:x[1] for x in [y.split('=') for y in msg.string().split(',')]}

    #   if len(s)>=6:

    #     bearing1 = np.float64(s['bearing'])
    #     bstate   = int(s['state'])

    #     min_rel_angle = self.beam_cfg['min_rel_angle']

    #     if bstate == 2:
    #       if bearing1>180:
    #         bearing1 -=360
    #       rel_bearing = bearing1 - self.ael_heading
    #       bcol = 'w'
    #     else:
    #       if bstate == 1:
    #         rel_bearing = bearing1
    #       else:
    #         rel_bearing = min_rel_angle
    #       bcol = 'w.'

    #     if rel_bearing > 180:
    #       rel_bearing -=360
    #     if rel_bearing <= -180:
    #       rel_bearing += 360
    #     if min_rel_angle > -1:
    #       rel_bearing = np.abs(rel_bearing)

    #     self.rel_bearing = rel_bearing


    # elif msg.is_name('BEAM_ANGLES'):
    #   rel_angles = [np.float64(x) for x in msg.string().split(',')]
    #   nangles    = len(rel_angles)

    #   self.beam_cfg['min_rel_angle'] = np.min(rel_angles)
    #   self.beam_cfg['max_rel_angle'] = np.max(rel_angles)

    #   if np.max(np.abs(rel_angles))<=90.1:
    #     self.beam_cfg['elevation'] = True
    #     self.beam_cfg['bearing_label'] = 'Elevation Angle [deg]'
    #   else:
    #     self.beam_cfg['elevation'] = False
    #     self.beam_cfg['bearing_label'] = 'Relative Bearing [deg]'








    # return True


  # ==================================================
  # ==================================================
  def make_plots(self):
    '''
    Generate Bokeh plots for BTR data.
    '''

    # logger.info('Making plots')

    # Generate placeholder plots:
    p_nav_y  = figure(plot_width=150, plot_height=500, sizing_mode='stretch_height')
    # p_nav_sm = figure(plot_width=150, plot_height=150, sizing_mode='fixed')
    p_nav    = figure(plot_width=500, plot_height=500, sizing_mode='scale_width')
    p_nav_x  = figure(plot_width=500, plot_height=150, sizing_mode='stretch_width')

    p_nav.xaxis.major_label_text_font_size = '0pt'
    p_nav.yaxis.major_label_text_font_size = '0pt'

    p_nav_x.xaxis.axis_label = 'X [km]'
    p_nav_y.yaxis.axis_label = 'Y [km]'

    p_nav_x.yaxis.axis_label = 'Depth [m]'
    p_nav_y.xaxis.axis_label = 'Depth [m]'

    p_nav_x.y_range.flipped = True
    p_nav_y.x_range.flipped = True


    # p_nav_sm.xaxis.axis_label = 'X [km]'
    # p_nav_sm.yaxis.axis_label = 'x [km]'


    # Add boxes
    # p_nav.patch(self.cfg['x_opbox'],self.cfg['y_opbox'],fill_color=None,line_width=4,line_color='red')
    p_nav.multi_polygons([self.cfg['x_opbox'],self.cfg['tgt_box_x']],[self.cfg['y_opbox'],self.cfg['tgt_box_y']],
                         fill_color='red',fill_alpha=0.1,line_width=1,line_color='red')
    p_nav.patch(self.cfg['tgt_box_x'],self.cfg['tgt_box_y'],fill_color=None,line_width=4,line_color='green')


    # Add AUV nav history
    node_hist = {key: [x[key] for x in self.node_reports] for key in self.node_reports[-1]}
    # node reports not converted to <x,y> km in handle_mail; convert here
    node_hist['x'] = [x/1000 for x in node_hist['x']]
    node_hist['y'] = [x/1000 for x in node_hist['y']]

    p_nav.line(x='x',y='y',source=node_hist,line_color='mediumorchid')
    p_nav_x.line(x='x',y='depth',source=node_hist,line_color='mediumorchid')
    p_nav_y.line(x='depth',y='y',source=node_hist,line_color='mediumorchid')


    # Add AUV nav latest
    p_nav.circle([node_hist['x'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4)
    p_nav_x.circle([node_hist['x'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4)
    p_nav_y.circle([node_hist['x'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4)


    # Add ARRAY, if data is available
    if (all([len(self.cable_shape[it])>0  for it in self.cable_shape.keys()]) and
        all([len(self.array[it])>0  for it in self.array.keys()])):

      p_nav.line(x='x',y='y',source=self.cable_shape,line_color='blue')
      p_nav_x.line(x='x',y='depth',source=self.cable_shape,line_color='blue')
      p_nav_y.line(x='depth',y='y',source=self.cable_shape,line_color='blue')

      p_nav.line(x='x',y='y',source=self.array,line_color='blue',line_width=2)
      p_nav_x.line(x='x',y='depth',source=self.array,line_color='blue',line_width=2)
      p_nav_y.line(x='depth',y='y',source=self.array,line_color='blue',line_width=2)


    # Add BUOY, if data is available
    if all(x in self.cfg.keys() for x in ['buoy_x','buoy_y']):
      p_nav.circle([self.cfg['buoy_x']],[self.cfg['buoy_y']],color='red',size=8)


    dd = Div()
    # dd.text = '<h6>'+env_name.split('/')[-1].replace('_',' ')+'</h6>'
    dd.text = 'small uVis – vehicle track : %f' % (self.moos_time)
    dd.align = 'center'
    dd.sizing_mode = 'stretch_width'

    pp = gridplot([[None,dd],[p_nav_y,p_nav],[None,p_nav_x]],toolbar_location='right',sizing_mode='scale_width')

    self.got_btr = False

    return(json_item(pp, self.cfg['target_id']))


  # ==================================================
  # ==================================================
  def run_replay(self):

    if not hasattr(self,'replay'):
      self.replay = {'index'    : 0,
                     'fps'      : 1/2,
                     'time_pre' : time.time(),
                     }

      logger.info('Configuring REPLAY mode')

    else:

      return

      # SMALL_UVIS REPLAY NOT IMPLEMENTED YET! The following is a skeleton for dev:

      if ( time.time() >= ( self.replay['time_pre'] + 1/self.replay['fps'] )
           and (self.replay['index'])<len(self.replay['env_list'])
          ):

        self.replay['time_pre'] = time.time()
        self.env_name = self.replay['env_list'][self.replay['index']]
        self.replay['index']+=1

        return self.make_plots()

    # If nothing special to return:
    return


#
