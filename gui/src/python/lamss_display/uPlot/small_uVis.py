#!/usr/bin/env python3

# import pymoos
# import os
import numpy as np
# import glob
# import yaml
import time
import logging
logger = logging.getLogger(__name__)

from lib_pylamss.nav_log_tools import read_node_report_to_dict, read_lamssPB_to_dict
import lib_pybellhop as pbel

from lib_pylamss.uPlot import uPlot
from lib_pylamss.Ansi import Ansi as ansi

tooltips = {"xy": [("name", "$name"),
                   ("x", "@x{0.00 }km"),
                   ("y", "@y{0.00 }km")],
            "xz": [("name", "$name"),
                   ("x", "@x{0.00 }km"),
                   ("depth", "@y{0.00 a}m")],
            "yz": [("name", "$name"),
                   ("depth", "@x{0.00 a}m"),
                   ("y", "@y{0.00 }km")],
            "ssp":[("c", "@c{0.00} m/s"),
                   ("depth", "@depth{0.00 a}m")],
           }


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
                'target_id'   : 'plot_uvis1'}

    self.vars_to_reg = ['MOOS_TIME',
                        'LOGGER_DIRECTORY',
                        'VEHICLE_NAME',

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
    self.array        = {'x':[],'y':[],'depth':[]}
    self.cable_shape  = {'x':[],'y':[],'depth':[]}

    for box_it in ['x_opbox','y_opbox','tgt_box_x','tgt_box_y']:
      if type(self.cfg[box_it])==str:
        self.cfg[box_it] = [np.float64(x)/1000 for x in self.cfg[box_it].split(',') if not x=='']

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

    self.start_app()


  # ==================================================
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, per behavior described
    in uPlot.handle_iterate()
    '''

    # Check if new NODE_REPORT data available for plotting
    if len(self.node_reports)>0:

      return self.make_plot_data()
      # return self.make_plots()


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


    elif msg.is_name('VEHICLE_NAME'):
      self.cfg['vname'] = msg.string()
      logger.info('Got '+ansi.b_yellow+msg.name()+ansi.reset)


    elif msg.is_name('NODE_REPORT'):
      try:
        s = read_node_report_to_dict(msg.string(),is_log=False)
      except:
        logger.error('Failed to process NODE_REPORT')
        return

      # Node report reader pads with zeros; check that not all values are zero:
      # if all([len(s[key])==1 for key in ['x','y','lat','lon','depth']]):
      if any([not s[key]==0 for key in ['x','y','lat','lon','depth']]):
        if s['name']==self.cfg['vname'] and (len(self.node_reports)==0 or s['time']>self.node_reports[-1]['time']):
          self.node_reports.append(s)
          self.node_reports = self.node_reports[-self.cfg['hist_length']:]

          logger.info('Got '+ansi.b_yellow+'NODE_REPORT'+ansi.reset+' update for ' + s['name'])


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


    # return True


  # ==================================================
  # ==================================================
  def make_plot_data(self):
    '''
    Package small_uVis data for client-side rendering
    with BokehJS.
    '''

    # Define dictionary to match BokehJS data sources
    plot_data = {}
    plot_opts = {}

    # logger.info('Making plots')

    # Add boundary boxes: op_box, target box
    plot_data['op_box'] = {'xs':[[[ self.cfg['x_opbox'],self.cfg['tgt_box_x'] ]]],
                           'ys':[[[ self.cfg['y_opbox'],self.cfg['tgt_box_y'] ]]],
                           }

    plot_data['tgt_box'] = {'x':self.cfg['tgt_box_x'],
                            'y':self.cfg['tgt_box_y'],
                            }

    # Add BUOY, if data is available
    if all(x in self.cfg.keys() for x in ['buoy_x','buoy_y']):
      plot_data['buoy'] = {'x':[self.cfg['buoy_x']/1000],
                           'y':[self.cfg['buoy_y']/1000],
                           }
    else:
      plot_data['buoy'] = {'x':[np.nan],
                           'y':[np.nan],
                           }

    # Add AUV nav history
    node_hist = {key: [x[key] for x in self.node_reports] for key in self.node_reports[-1]}
    # node reports not converted to <x,y> km in handle_mail; convert here
    node_hist['x'] = [x/1000 for x in node_hist['x']]
    node_hist['y'] = [x/1000 for x in node_hist['y']]

    plot_data['node_hist'] = {'x':node_hist['x'],
                              'y':node_hist['y'],
                              'depth':node_hist['depth'],
                              }

    # Add ARRAY, if data is available
    if (all([len(self.cable_shape[it])>0  for it in ['x','y','depth']]) and
        all([len(self.array[it])>0  for it in ['x','y','depth']])):

      plot_data['cable'] = self.cable_shape
      plot_data['array'] = self.array
    else:
      plot_data['cable'] = {'x':[np.nan],
                            'y':[np.nan],
                            'depth':[np.nan],
                            }
      plot_data['array'] = {'x':[np.nan],
                            'y':[np.nan],
                            'depth':[np.nan],
                            }


    plot_opts['timestamp'] = time.strftime('%Y-%m-%d %H:%M:%S %Z',time.gmtime(self.moos_time))

    logger.info(ansi.b_green+'Plot data updated!'+ansi.reset)

    return {'target_id':self.cfg['target_id'],'type':'plot_data','data':plot_data,'opts':plot_opts}


  # ==================================================
  # ==================================================
  def make_plots(self):
    '''
    Generate Bokeh plots for small_uVis data.
    '''

    from bokeh.plotting import figure, gridplot
    from bokeh.embed import json_item
    from bokeh.models import LinearColorMapper, ColorBar, Label, DatetimeTickFormatter, Div


    # logger.info('Making plots')

    # Generate placeholder plots:
    p_nav_y  = figure(plot_width=150, plot_height=350, sizing_mode='fixed',tooltips=tooltips['yz'])
    p_nav    = figure(plot_width=350, plot_height=350, match_aspect=True, sizing_mode='stretch_width',tooltips=tooltips['xy'])
    p_nav_sm = figure(plot_width=150, plot_height=150, match_aspect=True, sizing_mode='fixed',tooltips=tooltips['xy'])
    p_nav_x  = figure(plot_width=350, plot_height=150, sizing_mode='stretch_width',tooltips=tooltips['xz'])
    p_ctd    = figure(plot_width=150, plot_height=350, sizing_mode='fixed',tooltips=tooltips['ssp'])

    p_nav_sm.border_fill_color = 'lightskyblue'
    p_nav_sm.border_fill_alpha = 0.2

    p_ctd.border_fill_color    = 'lightskyblue'
    p_ctd.border_fill_alpha    = 0.2

    p_nav_x.x_range = p_nav.x_range
    p_nav_y.y_range = p_nav.y_range

    p_nav_x.y_range = p_nav_y.x_range

    p_nav.xaxis.major_label_text_font_size = '0pt'
    p_nav.yaxis.major_label_text_font_size = '0pt'

    p_nav_x.xaxis.axis_label = 'X [km]'
    p_nav_y.yaxis.axis_label = 'Y [km]'

    p_nav_x.yaxis.axis_label = 'Depth [m]'
    p_nav_y.xaxis.axis_label = 'Depth [m]'

    p_nav_x.y_range.flipped = True
    p_nav_y.x_range.flipped = True

    p_nav_sm.xaxis.axis_label = 'X [km]'
    p_nav_sm.yaxis.axis_label = 'Y [km]'

    p_ctd.xaxis.axis_label = 'c [m/s]'
    p_ctd.yaxis.axis_label = 'Depth [m]'
    p_ctd.xaxis.ticker.desired_num_ticks = 2
    p_ctd.xaxis.major_label_orientation  = 45
    p_ctd.y_range.flipped = True


    # Add boundary boxes: op_box, target box
    # p_nav.patch(self.cfg['x_opbox'],self.cfg['y_opbox'],fill_color=None,line_width=4,line_color='red')
    for item in [p_nav,p_nav_sm]:
      item.multi_polygons([[[ self.cfg['x_opbox'],self.cfg['tgt_box_x'] ]]],
                           [[[ self.cfg['y_opbox'],self.cfg['tgt_box_y'] ]]],
                           fill_color='red',fill_alpha=0.1,line_width=1,line_color='red',name='op_box')
      item.patch(self.cfg['tgt_box_x'],self.cfg['tgt_box_y'],fill_color=None,line_width=4,line_color='green',name='tgt_box')


    # Create renderer list
    p_render = []


    # Add BUOY, if data is available
    if all(x in self.cfg.keys() for x in ['buoy_x','buoy_y']):
      p_render.append(p_nav.circle([self.cfg['buoy_x']/1000],[self.cfg['buoy_y']/1000],color='red',size=8,name='buoy'))
      p_nav_sm.circle([self.cfg['buoy_x']/1000],[self.cfg['buoy_y']/1000],color='red',size=8,name='buoy')


    # Add AUV nav history
    node_hist = {key: [x[key] for x in self.node_reports] for key in self.node_reports[-1]}
    # node reports not converted to <x,y> km in handle_mail; convert here
    node_hist['x'] = [x/1000 for x in node_hist['x']]
    node_hist['y'] = [x/1000 for x in node_hist['y']]

    p_render.append(p_nav.line(x='x',y='y',source=node_hist,line_color='mediumorchid',name='history'))
    p_nav_sm.line(x='x',y='y',source=node_hist,line_color='mediumorchid',name='history')
    p_nav_x.line(x='x',y='depth',source=node_hist,line_color='mediumorchid',name='history')
    p_nav_y.line(x='depth',y='y',source=node_hist,line_color='mediumorchid',name='history')


    # Add AUV nav latest
    p_nav.circle([node_hist['x'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4,name='vehicle')
    p_nav_sm.circle([node_hist['x'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4,name='vehicle')
    p_nav_x.circle([node_hist['x'][-1]],[node_hist['depth'][-1]],color='mediumorchid',size=4,name='vehicle')
    p_nav_y.circle([node_hist['depth'][-1]],[node_hist['y'][-1]],color='mediumorchid',size=4,name='vehicle')


    # Add ARRAY, if data is available
    if (all([len(self.cable_shape[it])>0  for it in ['x','y','depth']]) and
        all([len(self.array[it])>0  for it in ['x','y','depth']])):

      p_render.append(p_nav.line(x='x',y='y',source=self.cable_shape,line_color='blue',name='cable'))
      p_nav_sm.line(x='x',y='y',source=self.cable_shape,line_color='blue',name='cable')
      p_nav_x.line(x='x',y='depth',source=self.cable_shape,line_color='blue',name='cable')
      p_nav_y.line(x='depth',y='y',source=self.cable_shape,line_color='blue',name='cable')

      p_render.append(p_nav.line(x='x',y='y',source=self.array,line_color='blue',line_width=2,name='array'))
      p_nav_sm.line(x='x',y='y',source=self.array,line_color='blue',line_width=2,name='array')
      p_nav_x.line(x='x',y='depth',source=self.array,line_color='blue',line_width=2,name='array')
      p_nav_y.line(x='depth',y='y',source=self.array,line_color='blue',line_width=2,name='array')


    # Use renderer list to set auto x/y limits
    p_nav.x_range.renderers = p_render
    p_nav.y_range.renderers = p_render


    dd = Div()
    dd.text = 'small uVis – vehicle track : %s' % (time.strftime('%Y-%m-%d %H:%M:%S %Z',time.gmtime(self.moos_time)))
    dd.align = 'center'
    dd.sizing_mode = 'stretch_width'


    # Add CTD : Sound Speed plot complement
    if len(self.sound_speed['c'])>0:
      p_ctd.circle(x='c',y='depth',source=self.sound_speed)


    pp = gridplot([[None,dd],[p_nav_y,p_nav],[p_nav_sm,p_nav_x]],toolbar_location='right',sizing_mode='scale_width')

    ret_list = []
    try:
      ret_list.append(json_item(pp, self.cfg['target_id']))
    except:
      logger.warning(ansi.b_magenta+'Could not export JSON for '+self.name+':'+self.cfg['target_id']+ansi.reset)

    try:
      ret_list.append(json_item(p_ctd, 'plot_uvis3'))
    except:
      logger.warning(ansi.b_magenta+'Could not export JSON for '+self.name+':'+self.cfg['target_id']+ansi.reset)

    return(ret_list)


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


# ==================================================
# ==================================================
# This section defines how the program should behave
# when called directly, rather than as an import to
# another program
if __name__=='__main__':

  import time
  import sys
  import websockets
  import asyncio

  # Logger should be configured by 'primary' program
  logging.basicConfig(
    level=logging.DEBUG,
    format='%(asctime)s | %(name)s.%(funcName)-16s %(levelname)-8s : %(message)s',
    datefmt='[%Y-%m-%d %H:%M:%S]')
  logging.Formatter.converter = time.gmtime

  # disable all loggers from different files
  for mod in ['asyncio','asyncio.coroutines','websockets.client','websockets.protocol']:
    logging.getLogger(mod).setLevel(logging.ERROR)

  kwargs = {}

  if len(sys.argv)>1:
    kwargs['config'] = sys.argv[1]
  if len(sys.argv)>2:
    kwargs['name'] = sys.argv[2]

  # create instance of our class
  stub = SmalluVis(**kwargs)

  logger = logging.getLogger(stub.name)

  asyncio.get_event_loop().run_until_complete(asyncio.gather(
    stub.websocket_client(),stub.iterate_looper()))
  asyncio.get_event_loop().run_forever()

