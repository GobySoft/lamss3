#!/usr/bin/env python3

import numpy as np
from scipy.interpolate import interp1d
import time
import logging
logger = logging.getLogger(__name__)

from lib_pylamss.nav_log_tools import read_node_report_to_dict, read_lamssPB_to_dict
import lib_pybellhop as pbel

from lib_pylamss.uPlot import uPlot
from lib_pylamss.Ansi import Ansi as ansi

tooltips = {"line": [("noise", "@x{0.00} dB"),
                     ("bearing", "@y{0.00} deg")],
            "btr" : [("index", "$x{0}"),
                     ("bearing", "$y{0.00} deg"),
                     ("noise", "@{image} dB")]}

class BTRPlot(uPlot):
  '''
  BTRPlot is a child class of uPlot
  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):

    ## 1) Define custom defaults for uPlot's attributes
    self.name = 'btr_plot'
    self.cfg = {'min_angle'   : 0,
                'max_angle'   : 180,
                'nbeam'       : 47,

                'hist_length' : 100,
                'target_id'   : 'plot_btr1'}

    self.vars_to_reg = ['MOOS_TIME',
                        # 'IN_BTR_DB',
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
    self.bstat = 0

    ## 4) Process additional argument-accessible values
    # switch args
    # if 'replay' in args:
    #   self.iterate = self.run_replay

    # keyword args
    # for arg in list(kwargs.keys()):
    # if 'dir' in kwargs.keys():
    #   self.cfg['directory'] = kwargs['dir']
    #   self.cfg.pop('dir')
    if 'btr_src' in self.cfg:
      self.vars_to_reg.append(self.cfg['btr_src'])
      if self.cfg['btr_src']=='BEAM_DATA':
        self.vars_to_reg.append('BEAM_ANGLES')
        self.vars_to_reg.append('AEL_HEADING')
        self.vars_to_reg.append('BEARING_STAT')
        self.ael_hdg = 0
    else:
      self.vars_to_reg.append('IN_BTR_DB')

    self.start_app()


  # ==================================================
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, per behavior described
    in uPlot.handle_iterate()
    '''

    # Check if new BTR data available for plotting
    if self.got_btr:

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


    elif 'btr_src' in self.cfg.keys() and msg.is_name(self.cfg['btr_src']):

      logger.info('Got '+ansi.b_yellow+self.cfg['btr_src']+ansi.reset)

      s = msg.string()

      new_input_db = [np.float64(x) if not 'nan' in x.lower() else np.nan for x in s.split(',')]

      self.btr_data['frame'].append(self.btr_count)
      self.btr_data['time'].append( np.ceil( np.float64(self.moos_time) ) )

      if all([x>=0 for x in new_input_db]):
        self.btr_data['vals'].append( [10*np.log10(x) for x in new_input_db] )
      else:
        self.btr_data['vals'].append( [np.nan for x in new_input_db] )
        logger.warning('Received non-positive values in '+self.cfg['btr_src']+'; storing NaN line instead')

      # Trim data buffers by hist_length
      self.btr_data['frame'] = self.btr_data['frame'][-self.cfg['hist_length']:]
      self.btr_data['time']  = self.btr_data['time'][-self.cfg['hist_length']:]
      self.btr_data['vals']  = self.btr_data['vals'][-self.cfg['hist_length']:]

      self.btr_count +=1
      self.got_btr = True

    elif 'btr_src' in self.cfg.keys() and msg.is_name('BEAM_ANGLES'):
      logger.info('Got '+ansi.b_yellow+'BEAM_ANGLES'+ansi.reset)
      s = msg.string()
      self.abhm = [np.float64(x) for x in s.split(',')]

    elif msg.is_name('AEL_HEADING'):
      self.ael_hdg = msg.double()

    elif msg.is_name('BEARING_STAT'):

      logger.info('Got '+ansi.b_yellow+'BEARING_STAT'+ansi.reset)

      s = msg.string()
      brg = 0

      bstat_str = s[s.find('state=')+6:s.find('bearing=')-1]
      brg_str = s[s.find('bearing=')+8:s.find('xp=')-1]

      if len(bstat_str)>0 and len(brg_str)>0:
        self.bstat = int(bstat_str)
        brg = np.float64(brg_str)
        if self.bstat == 2:
          if brg > 180.0:
            brg = brg - 360.0
          rel_brg = brg-self.ael_hdg
        elif self.bstat == 1:
          rel_brg = brg
        else:
          rel_brg = 0

        while rel_brg > 180:
          rel_brg -= 360
        while rel_brg<=-180:
          rel_brg += 360

        if self.cfg['min_angle'] == 0:
          rel_brg = np.abs(rel_brg)

        if rel_brg > -180:
          self.brg_data['frame'].append(self.btr_count)
          self.brg_data['vals'].append(rel_brg)

          # When appending new data, make sure to trim by frame number
          mask = np.array(self.brg_data['frame']) > self.btr_count-self.cfg['hist_length']
          self.brg_data['frame'] = [self.brg_data['frame'][x] for x,y in enumerate(mask) if y]
          self.brg_data['vals']  = [self.brg_data['vals'][x]  for x,y in enumerate(mask) if y]

    elif msg.is_name('CONTACT_REPORT_IN'):

      logger.info('Got '+ansi.b_yellow+'CONTACT_REPORT_IN'+ansi.reset)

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

        if self.cfg['min_angle'] == 0:
          rel_brg = np.abs(rel_brg)

        if rel_brg > -180:
          self.brg_data['frame'].append(self.btr_count)
          self.brg_data['vals'].append(rel_brg)

          # When appending new data, make sure to trim by frame number
          mask = np.array(self.brg_data['frame']) > self.btr_count-self.cfg['hist_length']
          self.brg_data['frame'] = [self.brg_data['frame'][x] for x,y in enumerate(mask) if y]
          self.brg_data['vals']  = [self.brg_data['vals'][x]  for x,y in enumerate(mask) if y]
          # Only absolute tracks reported to topside
          self.bstat = 2;

    # return


  # ==================================================
  # ==================================================
  def make_plot_data(self):
    '''
    Package BTR data for client-side rendering with BokehJS.
    '''

    if (not type(self.abhm)==None and len(self.btr_data['frame'])>0):

      # Define dictionary to match BokehJS data sources
      plot_data = {}
      plot_opts = {}

      # Account for pixel width and non-uniform angular spacing
      xx = np.arange(self.btr_count-len(self.btr_data['vals']),self.btr_count+1)-0.5
      ynet = self.abhm
      yy = np.linspace(ynet[0],ynet[-1],len(ynet)*2+1)

      pix_width = np.gradient(yy)[0]


      # Trend and Last from true data record
      btr_mat = np.array(self.btr_data['vals']).T

      btr_trend = 10*np.log10(np.mean(10**(btr_mat/10),1))
      btr_latest = btr_mat[:,-1]

      plot_data['btr_lines'] = {'btr_trend':  list(btr_trend),
                                'btr_latest': list(btr_latest),
                                'ynet':       list(ynet)}


      # Waterfall from interpolated data, to enable use of image()
      btr_interp = interp1d(self.abhm,np.array(self.btr_data['vals']).T,axis=0)
      btr_mat    = btr_interp(yy)

      maxdb = np.max(btr_mat)

      plot_opts['cmap'] = {'low':maxdb-30, 'high':maxdb}
      plot_data['btr_image'] = {'image':[btr_mat.tolist()],
                                'x':[xx[0]],
                                'y':[yy[0]-pix_width/2],
                                'dw':[len(self.btr_data['vals'])],
                                'dh':[np.ptp(yy)+pix_width]}


      # Add any contact reports received
      if len(self.brg_data['frame'])>0:
        plot_opts['bstat'] = self.bstat

        brg_mask = [x > xx[0] for x in self.brg_data['frame']]

        plot_data['btr_contacts'] = {'frame' : [int(x) for x,y in zip(self.brg_data['frame'],brg_mask) if y],
                                     'vals'  : [float(x) for x,y in zip(self.brg_data['vals'],brg_mask) if y],
                                     }
      else:
        plot_data['btr_contacts'] = {'frame':[np.nan],
                                     'vals' :[np.nan]}

      plot_opts['timestamp'] = time.strftime('%Y-%m-%d %H:%M:%S %Z',time.gmtime(self.moos_time))

      # Finally, clear flag indicating new BTR data
      self.got_btr = False

    logger.info(ansi.b_green+'Plot data updated!'+ansi.reset)

    return {'target_id':self.cfg['target_id'],'type':'plot_data','data':plot_data,'opts':plot_opts}


  # ==================================================
  # ==================================================
  def make_plots(self):
    '''
    Generate Bokeh plots for BTR data.
    '''

    from bokeh.plotting import figure, gridplot
    from bokeh.embed import json_item
    from bokeh.models import LinearColorMapper, ColorBar, Label, DatetimeTickFormatter, Div


    if (not type(self.abhm)==None and len(self.btr_data['frame'])>0):

      # logger.info('Making plots')

      # Generate placeholder plots:
      p_net   = figure(plot_width=150, plot_height=350, sizing_mode='fixed',tooltips=tooltips['line'])
      p_btr   = figure(plot_width=750, plot_height=350, sizing_mode='stretch_width',tooltips=tooltips['btr'])


      # Match Trend/Last and waterfall angles
      p_net.xaxis.axis_label = 'Noise [dB]'
      p_net.xaxis.ticker.desired_num_ticks = 3
      p_net.yaxis.axis_label = 'Bearing [deg]'

      p_btr.xaxis.axis_label = 'Frame [index]'
      p_btr.yaxis.major_label_text_font_size = '0pt'

      p_net.y_range = p_btr.y_range


      # Account for pixel width and non-uniform angular spacing
      xx = np.arange(self.btr_count-len(self.btr_data['vals']),self.btr_count+1)-0.5
      ynet = self.abhm
      yy = np.linspace(ynet[0],ynet[-1],len(ynet)*2+1)

      pix_width = np.gradient(yy)[0]


      # Trend and Last from true data record
      btr_mat = np.array(self.btr_data['vals']).T

      btr_trend = 10*np.log10(np.mean(10**(btr_mat/10),1))
      btr_last = btr_mat[:,-1]

      p_net.line(btr_trend,ynet,legend_label='Trend')
      p_net.line(btr_last, ynet,color='red',legend_label='Latest')


      # Waterfall from interpolated data, to enable use of image()
      btr_interp = interp1d(self.abhm,np.array(self.btr_data['vals']).T,axis=0)
      btr_mat    = btr_interp(yy)

      maxdb = np.max(btr_mat)

      color_mapper =  LinearColorMapper(palette='Viridis256', low=maxdb-30, high=maxdb, nan_color='white')

      p_btr.image(image=[btr_mat],
                  x = xx[0] , y = yy[0]-pix_width/2,
                  dw= len(self.btr_data['vals']), dh= np.ptp(yy)+pix_width,
                  color_mapper  = color_mapper)

      color_bar = ColorBar(color_mapper=color_mapper,label_standoff=12, border_line_color=None, location=(0,0))
      p_btr.add_layout(color_bar, 'right')


      # Set render ranges
      p_btr.x_range.start = xx[0]
      p_btr.x_range.end   = xx[-1]

      p_btr.y_range.start = yy[0]
      p_btr.y_range.end   = yy[-1]

      # If contact reports received, add to plot
      if len(self.brg_data['frame'])>0:
        if self.bstat==1:
          p_btr.circle(x='frame',y='vals',source=self.brg_data,color='white')
        elif self.bstat==2:
          p_btr.circle(x='frame',y='vals',source=self.brg_data,color='red')

      # Add annotations
      p_btr.title.text = 'Beam Power [dB]'
      p_btr.title_location = 'right'
      p_btr.title.align = 'center'

      dd = Div()
      dd.text = 'Bearing Time Record : %s' % (time.strftime('%Y-%m-%d %H:%M:%S %Z',time.gmtime(self.moos_time)))
      dd.align = 'center'
      dd.sizing_mode = 'stretch_width'

      pp = gridplot([[None,dd],[p_net,p_btr]],toolbar_location='right',sizing_mode='scale_width')

      # Finally, clear flag indicating new BTR data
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

      # BTR REPLAY NOT IMPLEMENTED YET! The following is a skeleton for dev:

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
  stub = BTRPlot(**kwargs)

  logger = logging.getLogger(stub.name)

  asyncio.get_event_loop().run_until_complete(asyncio.gather(
    stub.websocket_client(),stub.iterate_looper()))
  asyncio.get_event_loop().run_forever()

