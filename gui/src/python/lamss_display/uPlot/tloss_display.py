#!/usr/bin/env python3

# import pymoos
import os
import numpy as np
import glob
# import yaml
import time
import logging
logger = logging.getLogger(__name__)

from lib_pylamss.nav_log_tools import read_node_report_to_dict, read_lamssPB_to_dict
import lib_pybellhop as pbel

from lib_pylamss.uPlot import uPlot
from lib_pylamss.Ansi import Ansi as ansi

tooltips = {"TL"  : [("range", "$x{0.00 }km"),
                     ("depth", "$y{0.00 a}m"),
                     ("TL", "@{image} dB")],
            "ssp" : [("c", "@x{0.00} m/s"),
                     ("depth", "@y{0.00 a}m")]}

class TLossDisplay(uPlot):
  '''
  TLossDiplay is a child class of uPlot
  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):

    # 0) Collect LAMSS_HOME from env for default directory
    LAMSS_HOME = os.getenv('LAMSS_HOME')
    if LAMSS_HOME==None:
      LAMSS_HOME = os.path.expanduser('~')

    self.LAMSS_HOME = LAMSS_HOME


    ## 1) Define custom defaults for uPlot's attributes
    self.name = 'tloss_display'
    self.cfg = {'directory' : self.LAMSS_HOME+'/missions-lamss/.tmp',
                'vehicle1'  : 'unknown',
                'vehicle2'  : 'unknown',

                'min_r'     : 0,
                'max_r'     : 1000,
                'delta_r'   : 1e-9,

                'min_depth' : 0,
                'max_depth' : 300,
                'delta_z'   : 1e-9,

                'svp_interval' : 30,
                'shd_interval' : 30,
                'target_id': 'plot_tloss1'}

    self.vars_to_reg = ['MOOS_TIME',
                        'TLOSS_TARGET',
                        'TLOSS_VEHICLE',
                        'LOGGER_DIRECTORY',
                        'SVP_RESPONSE',
                        'NODE_REPORT']

    ## 2) Run uPlot's initialization, load general defaults
    super().__init__(*args,**kwargs)

    ## 3) Define local defaults

    self.node_reports = [{},{}]
    self.node_history = {'r':[],'depth':[]}
    # self.node_reports = [{'x':0,'y':0},{'x':0,'y':0}]
    # self.node_history = {'x':[0],'y':[0]}

    # self.got_all_reports  = False
    self.new_config   = False
    self.got_svp      = False

    self.moos_time = 0
    self.last_svp_req = 0
    self.last_shd_req = 0
    self.last_shd_update = 0


    ## 4) Process additional argument-accessible values
    # switch args
    # if 'replay' in args:
    #   self.iterate = self.run_replay

    # keyword args
    # for arg in list(kwargs.keys()):
    if 'dir' in kwargs.keys():
      self.cfg['directory'] = kwargs['dir']
      self.cfg.pop('dir') # values in kwargs are loaded to self.cfg; clear shorthand key

    if 'mission_root' in kwargs.keys():
      self.cfg['directory'] = self.cfg['directory'].format(MISSION_ROOT=kwargs['mission_root'])

    if not self.cfg['directory'].endswith('/'):
      self.cfg['directory'] = self.cfg['directory']+'/'

    self.start_app()


  # ==================================================
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, per behavior described
    in uPlot.handle_iterate()
    '''

    # Determine if new SVP request is needed:
    if ( time.time() > (self.last_svp_req + self.cfg['svp_interval']) ):
      svp_req = self.make_svp_request()
      if not svp_req == None:
        logger.info('Posting '+ansi.b_blue+'SVP_REQUEST'+ansi.reset)
        self.pmc.notify('SVP_REQUEST',svp_req)
        self.last_svp_req = time.time()


    # Determine if new SHD (BELLHOP) request is needed:
    if ( time.time() > (self.last_shd_req + self.cfg['shd_interval']) ):
      shd_req = self.make_bellhop_request()
      if not shd_req == None:
        logger.info('Posting '+ansi.b_blue+'BELLHOP_REQUEST'+ansi.reset)
        self.pmc.notify('BELLHOP_REQUEST',shd_req)
        self.last_shd_req = time.time()


    # Determine if new SHD (BELLHOP) update is available for plotting:
    if ( time.time() > (self.last_shd_update + self.cfg['shd_interval']) ):
      # Check target directory for SHD files:   (assumes original ENV file is likewise available!)

      shd_list = sorted(glob.glob(self.cfg['directory']+'tloss*.shd'),key=lambda x: x[:-4].split('_')[-1])

      shdfil = None

      if len(shd_list)>0 and os.path.getmtime(shd_list[-1]) < time.time()-1:
        # Latest file last modded more than 1sec ago, assume file is now complete
        shdfil = shd_list[-1]
      elif len(shd_list)>1:
        # Latest file may still be open by bellhop; use second-to-last file
        shdfil = shd_list[-2]

      # If more recent file than last plot is now available, proceed with plotting
      if not shdfil==None and os.path.getmtime(shdfil)>self.last_shd_update:

        # Check if new_config clears before plotting:
        if self.new_config and '%s_%s_to_%s'%(self.name,self.cfg['vehicle1'],self.cfg['vehicle2']) in shdfil:
          self.new_config = False

        if not self.new_config:

          logger.info('Requesting figure; len(shd_list)=%d'%(len(shd_list)))
          self.env_name = shdfil[:-4]+'.env'
          self.last_shd_update = os.path.getmtime(shdfil)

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

    elif msg.is_name('SVP_RESPONSE'):

      s = msg.string()
      s_id = read_lamssPB_to_dict(s)['request_id']
      svp_res_buf = s[s.find('water_column'):]

      # From MATLAB version, would write empty file
      # if not self.got_svp:
      #   with open('svp.txt','w') as oF:
      #     fprintf(oF,self.svp_res+'\n')

      if s_id == 1:
        logger.info('Got '+ansi.b_yellow+'SVP_RESPONSE'+ansi.reset+' with id ' + str(s_id))
        self.svp_res = svp_res_buf
        self.got_svp = True

    elif msg.is_name('TLOSS_TARGET'):
      self.cfg['vehicle1'] = msg.string()
      self.new_config = True
      self.svp_res = ''
      self.node_history = {'r':[],'depth':[]}
      logger.info('Got '+ansi.b_yellow+msg.name()+ansi.reset)

    elif msg.is_name('TLOSS_VEHICLE'):
      self.cfg['vehicle2'] = msg.string()
      self.new_config = True
      self.svp_res = ''
      self.node_history = {'r':[],'depth':[]}
      logger.info('Got '+ansi.b_yellow+msg.name()+ansi.reset)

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
        for it in range(len(self.node_reports)):
          if s['name']==self.cfg['vehicle'+str(it+1)]:
            if self.node_reports[it]=={} or s['time']>self.node_reports[it]['time']:
              self.node_reports[it] = s
              logger.info('Got '+ansi.b_yellow+'NODE_REPORT'+ansi.reset+' update for ' + s['name'])

    # return True


  # ==================================================
  # ==================================================
  def make_plot_data(self):
    '''
    Generate plot data for bellhop environment file
    identified by the class member `self.env_name`
    (*.env file), containing path to file. Matching
    *.shd file (by name) will be automatically sought.
    Rendering is performed client-side via BokehJS.
    '''

    # Define dictionary to match BokehJS data sources
    plot_data = {}
    plot_opts = {}

    # use local name for convenience
    env_name = self.env_name[:-4]

    logger.info('Processing ENV file:')
    logger.info(self.env_name)

    # new_env = pbel.read_env(self.cfg['directory']+env_name,'')
    try:
      new_env = pbel.read_env(env_name,'BELLHOP')
    except:
      logger.error('Could not read ENV file')
      return None


    ssp = {'z':np.array(new_env['SSP']['z']),
           'c':np.abs(new_env['SSP']['c'])}

    self.ssp = ssp

    plot_data['tl_ssp'] = {'c': ssp['c'], 'depth': ssp['z']}

    # Check for valid SHDFIL
    shd_exists = os.path.basename(env_name+'.shd') in os.listdir(self.cfg['directory'])
    logger.info( 'SHD file exists: ' + str(shd_exists) )
    if shd_exists:

      logger.info('Processing SHD file:')
      logger.info(env_name+'.shd')
      dep_mask = None

      shdfil = pbel.read_shd(env_name+'.shd')
      if shdfil==None:
        logger.error('Could not read SHD file')
        return None
      else:
        # if not shdfil==None:


        tl = np.abs(shdfil['pressure'].squeeze()[::-1,:])
        # tl[tl==0] = np.nan
        tl[tl==0] = 1e-6

        tl = 20*np.log10(tl)

        xx = [new_env['Pos']['r']['range'][it] for it in [0,-1]]
        yy = [new_env['Pos']['r']['z'][it] for it in [0,-1]]

        plot_data['tl_image'] = {'image': [tl.tolist()],
                                 'x': [xx[0]], 'y': [yy[-1]],
                                 'dw':[xx[-1]],'dh':[yy[-1]],
                                }

        plot_opts['cmap'] = {'low':-100,'high':-40}

        # Define depth-based mask for auto-scaling
        dep_mask = ssp['z']<yy[-1]

    else:
      # Define depth-based mask for auto-scaling
      dep_mask = ssp['z']<self.cfg['max_depth']

      # mytext = Label(x=0, y=0, text='here your text')
      # shd.add_layout(mytext)

    if all([not x=={} for x in self.node_reports]):
      veh1 = self.node_reports[0]
      veh2 = self.node_reports[1]

      rr = ((veh1['x']-veh2['x'])**2+(veh1['y']-veh2['y'])**2)**(1/2)/1000
      self.node_history['r'].append(rr)
      self.node_history['depth'].append(veh2['depth'])

      logger.info('Adding NODE 1 (%s) at r=%f, depth=%f' % (veh1['name'],0,veh1['depth']))
      logger.info('Adding NODE 2 (%s) at r=%f, depth=%f' % (veh2['name'],rr,veh2['depth']))

      plot_data['labels'] = {'r':[0,rr],'depth':[veh1['depth'],veh2['depth']],
                             'names':[self.cfg['vehicle1'],self.cfg['vehicle2']]}

    if len(self.node_history['r'])>1:
      # shd.circle(x='r',y='depth',source=self.node_history,color='red')
      plot_data['veh2_hist'] = {'r':self.node_history['r'],'depth':self.node_history['depth']}

    if not type(dep_mask)==None:
      plot_data['tl_render'] = {'c':ssp['c'][dep_mask],'depth':ssp['z'][dep_mask]}

    plot_opts['timestamp'] = env_name.split('/')[-1].replace('_',' ')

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
    Generate Bokeh plots for bellhop environment file
    identified by the class member `self.env_name`
    (*.env file), containing path to file. Matching
    *.shd file (by name) will be automatically sought.
    '''

    from bokeh.plotting import figure, gridplot
    from bokeh.embed import json_item
    from bokeh.models import LinearColorMapper, ColorBar, Label, DatetimeTickFormatter, Div

    # logger.info('Making plots')

    # use local name for convenience
    env_name = self.env_name[:-4]

    logger.info('Processing ENV file:')
    logger.info(self.env_name)

    # new_env = pbel.read_env(self.cfg['directory']+env_name,'')
    try:
      new_env = pbel.read_env(env_name,'BELLHOP')
    except:
      logger.error('Could not read ENV file')
      return None


    ssp = {'z':np.array(new_env['SSP']['z']),
           'c':np.abs(new_env['SSP']['c'])}

    self.ssp = ssp

    # Generate placeholder plots:
    p_ssp = figure(plot_width=150, plot_height=350, sizing_mode='fixed',tooltips=tooltips['ssp'])
    shd   = figure(plot_width=750, plot_height=350, sizing_mode='stretch_width',tooltips=tooltips['TL'])

    # Plot SSP:
    p_ssp.xaxis.axis_label = 'Sound Speed [m/s]     ' # trailing white space needed to avoid text cropping in gridplot
    p_ssp.xaxis.ticker.desired_num_ticks = 3

    p_ssp.yaxis.axis_label = 'Depth [m]'
    p_ssp.y_range.flipped = True

    p_ssp.line(  ssp['c'], ssp['z'])
    p_ssp.circle(ssp['c'], ssp['z'])

    # Match SSP and SHD depths
    shd.y_range = p_ssp.y_range
    shd.xaxis.axis_label = 'Range [km]'

    # Check for valid SHDFIL
    shd_exists = os.path.basename(env_name+'.shd') in os.listdir(self.cfg['directory'])
    logger.info( 'SHD file exists: ' + str(shd_exists) )
    if shd_exists:

      logger.info('Processing SHD file:')
      logger.info(env_name+'.shd')
      dep_mask = None

      shdfil = pbel.read_shd(env_name+'.shd')
      if shdfil==None:
        logger.error('Could not read SHD file')
        return None
      else:
	      # if not shdfil==None:


        tl = np.abs(shdfil['pressure'].squeeze()[::-1,:])
        # tl[tl==0] = np.nan
        tl[tl==0] = 1e-6

        tl = 20*np.log10(tl)

        xx = [new_env['Pos']['r']['range'][it] for it in [0,-1]]
        yy = [new_env['Pos']['r']['z'][it] for it in [0,-1]]

        # check if bathy (*.bty) exists:
        # if os.path.basename(env_name+'.bty') in os.listdir(self.cfg['directory']):
        #   yy[-1] = self.cfg['max_depth']

        color_mapper =  LinearColorMapper(palette='Viridis256', low=-100, high=-40, nan_color='white')

        shd.yaxis.major_label_text_font_size = '0pt'

        shd.y_range.flipped = True
        shd.image(image=[tl],
                  x = xx[0] , y = yy[-1],
                  dw= xx[-1], dh= yy[-1],
                  color_mapper  = color_mapper)

        shd.image(image=[tl[:,::-1]],
                  x =-xx[-1], y = yy[-1],
                  dw= xx[-1], dh= yy[-1],
                  color_mapper  = color_mapper)

        shd.x_range.start = xx[0]
        shd.x_range.end   = xx[-1]

        # Define depth-based mask for auto-scaling
        dep_mask = ssp['z']<yy[-1]

        color_bar = ColorBar(color_mapper=color_mapper,label_standoff=12, border_line_color=None, location=(0,0))
        shd.add_layout(color_bar, 'right')

        shd.title.text = 'Transmission Loss [dB]'
        shd.title_location = 'right'
        shd.title.align = 'center'

    else:
      shd.x_range.start = 0
      shd.x_range.end   = 10
      # Define depth-based mask for auto-scaling
      dep_mask = ssp['z']<self.cfg['max_depth']

      # mytext = Label(x=0, y=0, text='here your text')
      # shd.add_layout(mytext)

    if all([not x=={} for x in self.node_reports]):
      veh1 = self.node_reports[0]
      veh2 = self.node_reports[1]

      rr = ((veh1['x']-veh2['x'])**2+(veh1['y']-veh2['y'])**2)**(1/2)/1000
      self.node_history['r'].append(rr)
      self.node_history['depth'].append(veh2['depth'])


      logger.info('Adding NODE 1 (%s) at r=%f, depth=%f' % (veh1['name'],0,veh1['depth']))
      shd.circle([0], [veh1['depth']],color='red',size=8)
      shd.add_layout(Label(x=0, y=veh1['depth'], text=self.cfg['vehicle1'],text_color='red'))

    # if not self.node_reports[1]=={}:
      # veh2['r'] = (veh2['x']**2+veh2['y']**2)**(1/2)/1000

      logger.info('Adding NODE 2 (%s) at r=%f, depth=%f' % (veh2['name'],rr,veh2['depth']))
      # shd.circle(x='x',y='y',source=veh2)
      shd.circle([rr], [veh2['depth']],color='red',size=8)
      shd.add_layout(Label(x=rr, y=veh2['depth'], text=self.cfg['vehicle2'],text_color='red'))

    if len(self.node_history['r'])>1:
      shd.circle(x='r',y='depth',source=self.node_history,color='red')

    if not type(dep_mask)==None:
	    rr = p_ssp.circle(ssp['c'][dep_mask], ssp['z'][dep_mask],size=0)
	    p_ssp.x_range.renderers = [rr]
	    p_ssp.y_range.renderers = [rr]


    dd = Div()
    # dd.text = '<h6>'+env_name.split('/')[-1].replace('_',' ')+'</h6>'
    dd.text = env_name.split('/')[-1].replace('_',' ')
    dd.align = 'center'
    dd.sizing_mode = 'stretch_width'

    pp = gridplot([[None,dd],[p_ssp,shd]],toolbar_location='right',sizing_mode='scale_width')

    return(json_item(pp, 'plot_tloss1'))


  # ==================================================
  # ==================================================
  def make_svp_request(self):
    '''
    Construct protobuf message 'SVP.Request' from
    current configuration
    '''

    if all([not x=={} for x in self.node_reports]):

      veh1 = self.node_reports[0]
      veh2 = self.node_reports[1]

      facr = self.cfg['max_r']/np.sqrt((veh2['x']-veh1['x'])**2+(veh2['y']-veh1['y'])**2)
      delr = np.max([self.cfg['max_r']/40.0, self.cfg['max_depth']/5.0])

      svp_req = ('@PB[netsim.SVP.protobuf.Request] request_id: 1 utc_time: %15f' % (veh2['time'])
                +' source_lat: %9f'   % (veh1['lat'])
                +' source_lon: %9f'   % (veh1['lon'])
                +' receiver_lat: %9f' % (veh1['lat']+(veh2['lat']-veh1['lat'])*facr)
                +' receiver_lon: %9f' % (veh1['lon']+(veh2['lon']-veh1['lon'])*facr)
                +' delta_range: %f'   % (delr)
                +' delta_depth: %f'   % (self.cfg['delta_z']) )

      return svp_req


  # ==================================================
  # ==================================================
  def make_bellhop_request(self):
    '''
    Construct protobuf message 'netsim::protobuf::iBellhopRequest' from
    current configuration
    '''

    cfg = self.cfg

    if self.got_svp:
      bellhop_req = '@PB[netsim.protobuf.iBellhopRequest] request_number: 301 water_column_action: OVERWRITE env { ' + self.svp_res
    else:
      bellhop_req = '@PB[netsim.protobuf.iBellhopRequest] request_number: 301 env { '

    bellhop_req += ('receivers { first { range: %f '   % (cfg['min_r'])
                   +'depth: %f } '                     % (cfg['min_depth'])
                   +'last { range: %f '                % (cfg['max_r'])
                   +'depth: %f } '                     % (cfg['max_depth'])
                   +'number_in_range: %d '             % (np.floor((cfg['max_r']-cfg['min_r'])/cfg['delta_r'])+1)
                   +'number_in_depth: %d '             % (np.floor((cfg['max_depth']-cfg['min_depth'])/cfg['delta_z'])+1)
                   +'} adaptive_info { contact: "%s" ' % cfg['vehicle1']
                   +'ownship: "%s" '                   % cfg['vehicle2']
                   +'auto_receiver_ranges: false '
                   +'auto_source_depth: true } }')

    return(bellhop_req)


  # ==================================================
  # ==================================================
  def handle_websocket(self,msg):
    if msg['name']=='tloss-send' and self.pmc.is_connected():
      if 'veh1' in msg:
        self.pmc.notify('TLOSS_VEHICLE',msg['veh1'])
      if 'veh2' in msg:
        self.pmc.notify('TLOSS_TARGET',msg['veh2'])

    return


  # ==================================================
  # ==================================================
  def run_replay(self):

    if not hasattr(self,'replay'):
      self.replay = {'index'    : 0,
                     'fps'      : 1/2,
                     'time_pre' : time.time(),
                     'env_list' : sorted(glob.glob(self.cfg['directory']+'tloss*.env'),key=lambda x: x[:-4].split('_')[-1]),
                     'shd_list' : sorted(glob.glob(self.cfg['directory']+'tloss*.shd'),key=lambda x: x[:-4].split('_')[-1]),
                     }

      logger.info('Configuring REPLAY mode')

    else:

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
	
  logging.getLogger('lib_pybellhop.read_env').setLevel(logging.ERROR)

  kwargs = {}

  if len(sys.argv)>1:
    kwargs['config'] = sys.argv[1]
  if len(sys.argv)>2:
    kwargs['name'] = sys.argv[2]

  # create instance of our class
  stub = TLossDisplay(**kwargs)

  logger = logging.getLogger(stub.name)

  asyncio.get_event_loop().run_until_complete(asyncio.gather(
    stub.websocket_client(),stub.iterate_looper()))
  asyncio.get_event_loop().run_forever()

