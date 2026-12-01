#/usr/bin/env python3

import pymoos
import numpy as np
import yaml
import json
import time
import logging

from . import moos_config

import asyncio
from websockets.asyncio.client import connect
from websockets.exceptions import ConnectionClosed
from websockets.protocol import State

# from bokeh.plotting import figure
# from bokeh.embed import file_html

## Local imports
from .Ansi import Ansi as ansi

logger = logging.getLogger(__name__)


## Define parent class for all plots
class uPlot:
  '''
  uPlot is the baseline object to use with uPlotMgr.
  As a parent class, it provides child classes with
  the capability to process configuration files, and

  '''

  # ==================================================
  # ==================================================
  def __init__(self,*args,**kwargs):
    '''
    To use inheritance with uPlot, use the following sequence:

    1) Define custom defaults for uPlot's attributes:
        uPlot will read arguments and apply values. Avoid overwriting
        argument-accessible values in your subclass!

        uPlot processes:
          * name='<new_process_name>'
          * config='<path_to_config_file>'

    2) Run uPlot's initialization, load general defaults:
        * Call super().__init__(**kwargs) if your class takes kwargs
        * Call super().__init__() otherwise

        uPlot will check whether each required attribute has already been
        assigned to `self` in order to avoid overwrites; if it hasn't, the
        default value will be assigned. After loading defaults, uPlot will
        read input arguments and

    3) Define local defaults:
        Values your class will need defined to avoid crashing.

    4) Process additional argument-accessible values:
        If you wish to add custom **kwargs capabilities, including
        overrides to local defaults.

    '''


    ## Define MOOS Client defaults
    if not hasattr(self,'server_host'):
      self.server_host = 'localhost'

    if not hasattr(self,'server_port'):
      self.server_port = 9000

    if not hasattr(self,'community'):
      self.community = 'unassigned'

    if not hasattr(self,'time_warp'):
      self.time_warp = 1

    if not hasattr(self,'name'):
      self.name = 'no_name'


    ## Define general defaults
    if not hasattr(self,'cfg'):
      self.cfg = {}

    if not hasattr(self,'vars_to_reg'):
      self.vars_to_reg = []

    if not hasattr(self,'plot_defaults'):
      self.plot_defaults = {'width' : 900,
                            'height': 150,
                            'tools'      : 'pan,box_zoom,ywheel_zoom,save,reset'}

    if not hasattr(self, 'save_flag'):
      self.save_flag = False

    if not hasattr(self, 'save_dir'):
      self.save_dir = './'

    if not hasattr(self, 'save_skip'):
      self.save_skip = 0

    if not hasattr(self, 'save_skip_ct'):
      # use -1 to signal "save first plot"
      self.save_skip_ct = -1


    # Update cfg to capture all input kwargs:
    self.cfg.update(kwargs)

    ## Process argument-accessible values
    # switch args
    if 'replay' in args or ('replay_flag' in self.cfg and self.cfg['replay_flag'] == True):
      self.iterate = self.run_replay
      self.is_replay = True
    else:
      self.is_replay = False

    # keyword args
    if 'name' in kwargs.keys():
      self.name = kwargs['name']

    if 'config' in kwargs.keys():
      self.read_config()

    if not 'apptick' in self.cfg:
      self.cfg.update({'apptick':4})

    # If server parameters passed via arguments,
    # override such values from config-file
    if 'server_host' in kwargs.keys():
      self.server_host = kwargs['server_host']
    if 'server_port' in kwargs.keys():
      self.server_port = kwargs['server_port']


    # unpack plot data save config
    if 'save_flag' in self.cfg and self.cfg['save_flag'] == True:
      self.save_flag = True

      if 'save_dir' in self.cfg:
        self.save_dir = self.cfg['save_dir']
      elif 'directory' in self.cfg:
        self.save_dir = self.cfg['directory']

      if 'save_skip' in self.cfg:
        self.save_skip = self.cfg['save_skip']

    if not self.save_dir.endswith('/'):
      self.save_dir = self.save_dir+'/'


    pymoos.set_moos_timewarp(self.time_warp)
    self.pmc = pymoos.comms()
    self.pmc.set_on_connect_callback(self.on_connect)
    self.pmc.set_on_mail_callback(self.on_new_mail)

    self.websockets = set()

    # end __init__()


  # ==================================================
  # ==================================================
  # Start sequence
  def start_app(self,*args):
    if not self.is_replay:
      logger.info('  Server Host = %s,' % (self.server_host)+
                  '  Server Port = %s,' % (self.server_port)+
                  '  Client Name = %s'  % (self.name))
      self.start_connection()

    self.log_config()
  # ==================================================
  def start_connection(self):
    '''
    Sequence for starting a connection to MOOSDB
    '''
    self.pmc.run(self.server_host,self.server_port,self.name)
    self.pmc.wait_until_connected(2000)

    return
  # ==================================================
  def on_connect(self):
    '''
    on_connect callback for pymoos.comms()
    '''
    for var in self.vars_to_reg:
      logger.info(self.name +' Register for '+var)
      self.pmc.register(var,0)

    return True
  # ==================================================
  def on_new_mail(self):
    '''
    on_new_mail callback for pymoos.comms()
    '''
    # logger.debug('Calling on_new_mail for ' + self.name)
    for msg in self.pmc.fetch():
      # logger.debug('Message name is %s' % (msg.name()) )
      # if not msg.name() in ['MOOS_TIME','NODE_REPORT','SVP_RESPONSE']:
      #   logger.info('Got '+ansi.b_yellow+msg.name()+ansi.reset)

      # an exception escaping this pymoos callback aborts the process
      try:
        self.handle_mail(msg)
      except Exception:
        logger.exception('Could not handle %s' % msg.name())
    # logger.debug('Done with on_new_mail')
    return True


  # ==================================================
  # ==================================================
  # Default handlers and iterate loop
  def iterate(self):
    '''
    Pointer to handle_iterate (default) or run_replay
    '''
    if self.pmc.is_connected():
      return self.handle_iterate()
  # ==================================================
  def handle_iterate(self):
    '''
    Handles local Iterate() logic, and posts any required
    messages to the MOOSDB via the uPlot-inherited self.pmc,
    an instance of pymoos.comms()

    Returns one of the following:

      - None   : if no new plots are generated
      - <dict> : dictionary obtained from Bokeh
      - <list> : list of <dict>, for multiple plots
    '''
    return
  # ==================================================
  def handle_mail(self,msg):
    '''
    Placeholder; handle individual messages in child class
    '''
    return
  # ==================================================
  def handle_websocket(self,msg):
    '''
    Placeholder; handle individual messages in child class
    '''
    return
  # ==================================================
  def make_plots(self):
    '''
    Placeholder; handle plot production in child class
    '''
    return
  # ==================================================
  def run_replay(self):
    '''
    Placeholder; handle replay in child class
    '''
    return


  # ==================================================
  # ==================================================
  # Config parser tools
  def read_config(self):
    moos_config.read_config(self,self.cfg['config'],self.name)
  # ==================================================
  def log_config(self):
    moos_config.log_config(self)

  # ==================================================
  # ==================================================
  # Handle saving figure data
  def do_save_check(self,msg):
    if self.save_flag:
      will_save = self.save_skip_ct >= self.save_skip or self.save_skip_ct == -1
      if will_save:
        fname = self.save_dir+self.name+'_'+str(time.strftime('%Y%m%dT%H%M%S',time.gmtime()))+'.json'
        with open(fname, 'w+') as oFile:
          oFile.write(msg)
        logger.info('saved msg to file : '+fname)

        # reset counter
        self.save_skip_ct = 0

      else:
        self.save_skip_ct += 1
        logger.info('skipping save : '+str(self.save_skip_ct)+' of '+str(self.save_skip)+' skipped')

    else:
      logger.debug('skipping save : save_flag='+str(self.save_flag))


  # ==================================================
  # ==================================================
  # Async handlers for standalone runs
  async def websocket_client(self):
    # MOOS config drops everything after '//', so the URL comes in two parts
    url = 'ws://%s:%s' % (self.cfg.get('display_center_host', 'localhost'),
                          self.cfg.get('display_center_port', 50002))
    while True:
      ws = None
      try:
        ws = await connect(url)
        self.websockets.add(ws)
        await ws.send('uplot_client')
        await ws.send(self.community)
        await ws.send(self.name)
        async for message in ws:
          logger.info('Received message : '+message)
          self.handle_websocket(json.loads(message))
          await asyncio.sleep(1)

      except OSError:
        logger.warning('Connection Failure : OSError (Could not connect to websocket server %s)' % url)
      except ConnectionClosed:
        logger.warning('Connection Failure : websockets.exceptions.ConnectionClosed')

      finally:
        logger.info('Connection closed')
        self.websockets.discard(ws)

      await asyncio.sleep(1)
  # ==================================================
  async def iterate_looper(self):
    while True:

      # self.iterate()

      msgs = []
      try:
        #logger.info('calling iterate')
        msg = self.iterate()
        if type(msg)==list:
          msgs.extend([json.dumps(it) for it in msg])
        elif type(msg)==dict:
          msgs.append(json.dumps(msg))
      except Exception:
        logger.exception( ansi.b_red + 'An ERROR occured while iterating ' + self.name + ansi.reset )

      for ws in list(self.websockets):
        if ws.state is State.OPEN:
          try:
            for msg in msgs:
              logger.info('sending msg : '+msg[:30]+'...')
              await ws.send(msg)
              self.do_save_check(msg)
          except ConnectionClosed:
            logger.warning('Connection closed while sending')
        else:
          # logger.info(ws.open,ws.closed)
          logger.info('No valid connection; not sending data')
      # await asyncio.sleep(1.0/self.cfg['apptick'])
      await asyncio.sleep(2.0)
      # time.sleep(1.0/stub.cfg['apptick'])
  # ==================================================
  async def run(self):
    await asyncio.gather(self.websocket_client(), self.iterate_looper())
