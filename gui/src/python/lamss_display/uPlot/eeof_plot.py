#!/usr/bin/env python3

import os
import numpy as np
import logging
logger = logging.getLogger(__name__)

from ..lib_pylamss.nav_log_tools import read_node_report_to_dict, read_lamssPB_to_dict
import netCDF4

from ..lib_pylamss.uPlot import uPlot
from ..lib_pylamss.Ansi import Ansi as ansi

tooltips = {"ssp":[("c", "@c{0.00} m/s"),
                   ("depth", "@depth{0.00 a}m")],
           }


class EEOFPlot(uPlot):
  '''
  EEOFPlot is a child class of uPlot
  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):

    ## 1) Define custom defaults for uPlot's attributes
    self.name = 'eeof_plot'
    self.cfg = {'directory'  : os.path.expandvars('$LAMSS_HOME/missions-lamss/'),
                'cruise_dir' : os.path.expandvars('$LAMSS_HOME/missions-lamss/cruise/current/data/environment/'),
                'eof_file'   : None,
                'vname'      : 'unknown',

                'min_depth'  : 0,
                'max_depth'  : 300,

                'alpha'      : 0.01,

                'hist_length': 100,
                'plot_step'  : 10,
                'target_id'  : 'plot_auv_eeof1'}

    self.vars_to_reg = ['DB_TIME',
                        'LOGGER_DIRECTORY',
                        'VEHICLE_NAME',

                        'NODE_REPORT',
                        'SOUND_SPEED',
                        # 'SOUND_SPEED_GRAM', # iBellhop
                        'CTD_SOUND_VELOCITY', #iCTD
                        'BATHY_Z',
                        ]

    ## 2) Run uPlot's initialization, load general defaults
    super().__init__(*args,**kwargs)

    ## 3) Define local defaults
    self.moos_time = 0
    self.last_plot_update = 0

    self.node_reports = []
    self.sound_speed  = {'c':[],'depth':[]}
    self.bathy        = {'x':[],'y':[],'depth':[]}

    self.got_ssp      = False
    self.got_bathy    = False

    eof_file = self.cfg['eof_file'] or self.cfg['cruise_dir']+'ssp_file.nc'
    if os.path.isfile(eof_file):
      ncFile = netCDF4.Dataset(eof_file,'r')

      self.eeof = {'depth'    : np.ma.getdata(ncFile.variables['depth'][:]),
                   'num_eofs' : int(np.ma.getdata(ncFile.variables['num_eofs'][:]).item()),
                   'eofs'     : np.ma.getdata(ncFile.variables['eofs'][:]),
                   'weights'  : np.ma.getdata(ncFile.variables['weights'][:]),
                   'base_val' : np.ma.getdata(ncFile.variables['baseval'][:]),
                   'pdf_val'  : np.ma.getdata(ncFile.variables['pdf_val'][:]),
                   'pdf_freq' : np.ma.getdata(ncFile.variables['pdf_freq'][:]),
                   }

      self.ssp_binned   = {'c'     : self.eeof['depth'] * np.nan,
                           'depth' : self.eeof['depth'],
                           'lsq_fit' : self.eeof['depth'] * np.nan,
                          }

      self.bin_edges    = self.eeof['depth'][:-1]+np.diff(self.eeof['depth'])/2

    ## 4) Process additional argument-accessible values

    self.start_app()


  # ==================================================
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, per behavior described
    in uPlot.handle_iterate()
    '''

    # Check if new sound speed data available for plotting
    if (self.got_ssp and self.moos_time > (self.last_plot_update+
        self.cfg['plot_step'] ) ):

      return self.make_plot_data()
      # return self.make_plots()


  # ==================================================
  # ==================================================
  def handle_mail(self,msg):
    '''
    Update current configuration and system state (time, etc)
    from MOOS messages
    '''

    if msg.is_name('DB_TIME'):
      self.moos_time = msg.double()


    elif msg.is_name('VEHICLE_NAME'):
      logger.info('Changing vehicle name to %s' % (msg.string()))
      self.cfg['vname'] = msg.string()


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

          logger.info('got '+ansi.b_yellow+'NODE_REPORT'+ansi.reset+' update for ' + s['name'])


    elif msg.is_name('SOUND_SPEED') or msg.is_name('CTD_SOUND_VELOCITY'):
      if len(self.node_reports)>0:

        z = self.node_reports[-1]['depth']

        # Append to measurement history
        self.sound_speed['c'].append(msg.double())
        self.sound_speed['depth'].append(z)

        self.sound_speed['c']     = self.sound_speed['c'][-self.cfg['hist_length']:]
        self.sound_speed['depth'] = self.sound_speed['depth'][-self.cfg['hist_length']:]

        # Update SSP state vector
        idx = len(self.bin_edges[self.bin_edges<z])
        if np.isnan(self.ssp_binned['c'][idx]):
          self.ssp_binned['c'][idx] = msg.double()
        else:
          # select function here!
          self.ssp_binned['c'][idx] = self.get_binned_c(idx,msg.double())

        self.got_ssp = True


    elif msg.is_name('BATHY_Z'):
      if len(self.node_reports)>0:
        self.bathy['x'].append(self.node_reports[-1]['x']/1000)
        self.bathy['y'].append(self.node_reports[-1]['y']/1000)
        self.bathy['depth'].append(msg.double())

        self.bathy['x']     = self.bathy['x'][-self.cfg['hist_length']:]
        self.bathy['y']     = self.bathy['y'][-self.cfg['hist_length']:]
        self.bathy['depth'] = self.bathy['depth'][-self.cfg['hist_length']:]


  # ==================================================
  # ==================================================
  def make_plot_data(self):
    '''
    Package EEOF data for client-side rendering with BokehJS.
    '''

    # Define dictionary to match BokehJS data sources
    plot_data = {}
    plot_opts = {}

    # Add measurement and trend (left:ctd)
    plot_data['ssp_measured'] = self.sound_speed
    plot_data['ssp_binned'] = self.ssp_binned
    plot_data['ssp_base'] = {'c':    self.eeof['base_val'],
                             'depth':self.eeof['depth']}

    plot_opts['max_depth'] = self.cfg['max_depth']

    # Check if LSq is possible (from number of valid entries):
    if sum(~np.isnan(self.ssp_binned['c']))>self.eeof['num_eofs']:
      logger.debug('Performing lsq_fit prep')
      mask = ~np.isnan(self.ssp_binned['c'])

      my_depths   = self.eeof['depth'][mask]
      my_eeofs    = self.eeof['eofs'][:,mask].T
      my_base_val = self.eeof['base_val'][mask]

      my_c = np.array(self.ssp_binned['c'])[mask]

      try:
        # new_weights = np.linalg.lstsq(my_eeofs.T,my_c-my_base_val,rcond=None)
        new_weights = np.linalg.lstsq(
                          np.dot(my_eeofs.T,my_eeofs)
                          +(self.cfg['alpha'])*np.eye(self.eeof['num_eofs']),
                          np.dot(my_eeofs.T,my_c-my_base_val),
                          rcond=None)

        self.ssp_binned['lsq_fit'] = self.eeof['base_val']+np.dot(self.eeof['eofs'].T,new_weights[0])
        plot_data['ssp_binned'] = self.ssp_binned
      except:
        logger.info(ansi.b_magenta + 'Could not perform LSq fit with Tikhonov regularization' + ansi.reset)


    self.got_ssp = False
    self.last_plot_update = self.moos_time

    # All np.ndarray must be converted to list
    for src in plot_data:
      for key in plot_data[src]:
        if type(plot_data[src][key])==np.ndarray:
          if hasattr(plot_data[src][key],'tolist'):
            plot_data[src][key] = plot_data[src][key].tolist()
          else:
            plot_data[src][key] = list(plot_data[src][key])

    logger.info(ansi.b_green+'Plot data updated!'+ansi.reset)

    return {'target_id':self.cfg['target_id'],'type':'plot_data','data':plot_data,'opts':plot_opts}


  # ==================================================
  # ==================================================
  def make_plots(self):
    '''
    Generate Bokeh plots for EEOF data.
    '''

    from bokeh.plotting import figure, gridplot
    from bokeh.embed import json_item
    from bokeh.models import LinearColorMapper, ColorBar, Label, DatetimeTickFormatter, Div

    # logger.info('Making EEOF plot')

    # Generate placeholder plots:
    p_ctd    = figure(frame_width=100, frame_height=300, tooltips=tooltips['ssp'])
    p_eof    = figure(frame_width=100, frame_height=300, tooltips=tooltips['ssp'])


    # Add measurement and trend (left:ctd)
    p_ctd.scatter(x='c',y='depth',source=self.sound_speed,color='gray',alpha=.1,legend_label='Measurement')
    p_ctd.line(x='c',y='depth',source=self.ssp_binned,legend_label='Trend')


    # Add baseline and measurement trend (right:eeof)
    p_render = []
    mask = self.eeof['depth']<=self.cfg['max_depth']

    p_eof.line(x='c',y='depth',source=self.ssp_binned,line_width=2,legend_label='Trend')
    p_eof.line(self.eeof['base_val'],self.eeof['depth'],
               color='black',alpha=.2,legend_label='Baseline')
    p_render.append( p_eof.line(self.eeof['base_val'][mask],self.eeof['depth'][mask],
               color='black',alpha=.2,legend_label='Baseline') )

    # Check if LSq is possible (from number of valid entries):
    if sum(~np.isnan(self.ssp_binned['c']))>self.eeof['num_eofs']:
      mask = ~np.isnan(self.ssp_binned['c'])

      my_depths   = self.eeof['depth'][mask]
      my_eeofs    = self.eeof['eofs'][:,mask].T
      my_base_val = self.eeof['base_val'][mask]

      my_c = np.array(self.ssp_binned['c'])[mask]

      try:
        # new_weights = np.linalg.lstsq(my_eeofs,my_c-my_base_val,rcond=None)
        new_weights = np.linalg.lstsq(
                                np.dot(my_eeofs.T,my_eeofs)
                                +(self.cfg['alpha'])*np.eye(self.eeof['num_eofs']),
                                np.dot(my_eeofs.T,my_c-my_base_val),
                                rcond=None)

        self.ssp_binned['lsq_fit'] = self.eeof['base_val']+np.dot(self.eeof['eofs'].T,new_weights[0])

        p_eof.line(x='lsq_fit',y='depth',source=self.ssp_binned,color='red',legend_label='LSq fit')

        mask = self.ssp_binned['depth']<=self.cfg['max_depth']
        p_render.append( p_eof.line(self.ssp_binned['lsq_fit'][mask],self.ssp_binned['depth'][mask],color='red',legend_label='LSq fit'))

      except:
        logger.error(ansi.red+'Failed to compute Least Squares fit'+ansi.reset)

    # === === === === === === ===
    # Formatting / style settings

    p_ctd.y_range = p_eof.y_range
    p_ctd.x_range = p_eof.x_range

    for it in [p_ctd,p_eof]:
      it.xaxis.axis_label = 'c [m/s]'
      it.yaxis.axis_label = 'Depth [m]'
      it.xaxis.ticker.desired_num_ticks = 2
      it.xaxis.major_label_orientation  = 45
      it.y_range.flipped = True

    # Set renderers (for X,Y limits)
    p_eof.y_range.renderers = p_render
    p_eof.x_range.renderers = p_render

    p_ctd.legend[0].click_policy = 'hide'
    p_eof.legend[0].click_policy = 'hide'

    p_ctd.add_layout(p_ctd.legend[0],'left')
    p_eof.add_layout(p_eof.legend[0],'right')


    # Assemble and return
    ret_list = []
    try:
      ret_list.append(json_item(gridplot([[p_ctd,p_eof]],toolbar_location='right'), self.cfg['target_id']))
    except:
      logger.warning(ansi.b_magenta+'Could not export JSON for '+self.name+':'+self.cfg['target_id']+ansi.reset)

    self.got_ssp = False
    self.last_plot_update = self.moos_time

    return(ret_list)


  # ==================================================
  # ==================================================
  def get_binned_c(self,idx,val):
    return (self.ssp_binned['c'][idx]+val)/2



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

      # EEOF REPLAY NOT IMPLEMENTED YET! The following is a skeleton for dev:


# ==================================================
# ==================================================
# This section defines how the program should behave
# when called directly, rather than as an import to
# another program
if __name__=='__main__':

  import time
  import sys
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
  stub = EEOFPlot(**kwargs)

  logger = logging.getLogger(stub.name)

  asyncio.run(stub.run())

