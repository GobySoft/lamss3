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


class BTRPlot(uPlot):
  '''
  TLossDiplay is a child class of uPlot
  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):

    ## 1) Define custom defaults for uPlot's attributes
    self.name = 'btr_plot_topside'
    self.cfg = {'min_angle'   : 0,
                'max_angle'   : 180,
                'nbeam'       : 47,

                'hist_length' : 100}

    self.vars_to_reg = ['MOOS_TIME',
                        'IN_BTR_DB',
                        'CONTACT_REPORT_IN']

    ## 2) Run uPlot's initialization, load general defaults
    super().__init__(*args,**kwargs)

    ## 3) Define local defaults

    self.got_btr        = False
    self.got_start_time = False

    self.moos_time = 0
    # self.rel_brg = -180
    self.abhm = None
    self.btr_data = {'frame':[],'vals':[],'time':[]}
    self.brg_data = {'frame':[],'vals':[]}
    self.btr_count = 0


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
      if not self.got_start_time:
        self.start_time = self.moos_time
        self.got_start_time = True


    elif msg.is_name('IN_BTR_DB'):

      logger.info('Got '+ansi.b_yellow+'IN_BTR_DB'+ansi.reset)

      s = msg.string()
      self.btr_data['frame'].append(self.btr_count)
      self.btr_data['time'].append( np.ceil( np.float64(s[s.find('time=')+5:s.find('values=')-1]) ) )
      self.btr_data['vals'].append( [np.float64(x) for x in s.split('values={')[1].split('}')[0].split(',')] )

      # Trim data buffers by hist_length
      self.btr_data['frame'] = self.btr_data['frame'][-self.cfg['hist_length']:]
      self.btr_data['time']  = self.btr_data['time'][-self.cfg['hist_length']:]
      self.btr_data['vals']  = self.btr_data['vals'][-self.cfg['hist_length']:]

      nbeam = len(self.btr_data['vals'][-1])
      bmno = np.arange(nbeam)

      wn_str = s[s.find('wavenumber=')+11:s.find('ambiguous=')-1]
      amb_str = s[s.find('ambiguous=')+10:]

      if amb_str=='true':
        self.cfg['min_angle'] = 0
        self.cfg['max_angle'] = 180
      else:
        self.cfg['min_angle'] = -180
        self.cfg['max_angle'] = 180

      if wn_str=='true':
        self.abhm = self.cfg['min_angle'] + np.arccos(1.0-(bmno)/(nbeam-1.0)*2.0)*(self.cfg['max_angle']-self.cfg['min_angle'])/np.pi
      else:
        self.abhm= self.cfg['min_angle'] + (self.cfg['max_angle']-self.cfg['min_angle'])*(bmno-1)/(nbeam-1)

      self.btr_count +=1
      self.got_btr = True


    elif msg.is_name('CONTACT_REPORT_IN'):

      s = msg.string()

      hdg_str = s[s.find('nav_hdg=')+8:s.find('nav_spd=')-1]
      brg_str = s[s.find('bearing=')+8:s.find('bearing_error=')-1]

      if len(hdg_str)>0 and len(brg_str)>0:
        hdg = np.float64(hdg_str)
        brg = np.float64(brg_str)

        rel_brg = brg-hdg
        while rel_brg > 180:
          rel_brg -= 360
        while rel_brg<=-180:
          rel_brg += 360

        if min_angle == 0:
          rel_brg = np.abs(rel_brg)

        if rel_brg > -180:
          self.brg_data['frame'].append(btr_count)
          self.brg_data['vals'].append(rel_brg)

    # return True


  # ==================================================
  # ==================================================
  def make_plots(self):
    '''
    Generate Bokeh plots for BTR data.
    '''

    # logger.info('Making plots')

    # Generate placeholder plots:
    p_btr   = figure(plot_width=750, plot_height=350, sizing_mode='stretch_width')

    # Match SSP and SHD depths
    p_btr.xaxis.axis_label = 'Frame [index]'
    p_btr.yaxis.axis_label = 'Bearing [deg]'

    btr_mat = np.array(self.btr_data['vals']).T

    maxdb = np.max(btr_mat)

    xx = np.arange(self.btr_count-len(self.btr_data['vals']),self.btr_count+1)-0.5
    yy = self.abhm

    color_mapper =  LinearColorMapper(palette='Viridis256', low=maxdb-30, high=maxdb, nan_color='white')

    p_btr.image(image=[btr_mat],
                x = xx[0] , y = yy[-1],
                dw= len(self.btr_data['vals']), dh= yy[-1],
                color_mapper  = color_mapper)

    p_btr.x_range.start = xx[0]
    p_btr.x_range.end   = xx[-1]

    # # Define depth-based mask for auto-scaling
    # dep_mask = ssp['z']<yy[-1]

    color_bar = ColorBar(color_mapper=color_mapper,label_standoff=12, border_line_color=None, location=(0,0))
    p_btr.add_layout(color_bar, 'right')

    p_btr.title.text = 'Signal Strength [dB]'
    p_btr.title_location = 'right'
    p_btr.title.align = 'center'

    if len(self.brg_data['frame'])>0:
      p_btr.circle(x='frame',y='vals',source=self.brg_data,color='white')

    dd = Div()
    # dd.text = '<h6>'+env_name.split('/')[-1].replace('_',' ')+'</h6>'
    dd.text = 'Bearing Time Record   %f' % (self.moos_time)
    dd.align = 'center'
    dd.sizing_mode = 'stretch_width'

    pp = gridplot([[dd],[p_btr]],toolbar_location='right',sizing_mode='scale_width')

    self.got_btr = False

    return(json_item(pp, 'plot_btr1'))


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

      pass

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
