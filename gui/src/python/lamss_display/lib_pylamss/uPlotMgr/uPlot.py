#/usr/bin/env python3

import pymoos
import numpy as np
import logging

from yaml import safe_load
from bokeh.plotting import figure
from bokeh.embed import file_html

## Local imports
from .Ansi import Ansi as ansi

## Logging configuration
# ansi = Ansi()

# logging.basicConfig(format='%(asctime)s | %(name)s: %(levelname)8s: %(message)s',
#                     datefmt='%m/%d/%Y %H:%M:%S',level=logging.DEBUG)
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
  def __init__(self,**kwargs):
    '''
    To use inheritance with uPlot, use the following sequence:

    1) Define custom defaults for uPlot's attributes:
        uPlot will read arguments and apply values. Avoid overwriting
        argument-accessible values in your subclass!

        uPlot processes:
          * name='<new_process_name>'
          * cfg_file='<path_to_cfg_file>'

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


    ## Define general defaults
    if not hasattr(self,'name'):
      self.name = ''

    if not hasattr(self,'cfg'):
      self.cfg = {}

    if not hasattr(self,'vars_to_reg'):
      self.vars_to_reg = []

    if not hasattr(self,'plot_defaults'):
      self.plot_defaults = {'plot_width' : 900,
                            'plot_height': 150,
                            'tools'      : 'pan,box_zoom,ywheel_zoom,save,reset'}

    if not hasattr(self,'server_host'):
      self.server_host = 'localhost'

    if not hasattr(self,'server_port'):
      self.server_port = 9000


    ## Process argument-accessible values
    if 'name' in kwargs.keys():
      self.name = kwargs['name']

    if 'cfg_file' in kwargs.keys():
      self.read_config(kwargs['cfg_file'],self.name)
    elif hasattr(self,'cfg_file'):
      self.read_config(self.cfg_file,self.name)

    self.c = pymoos.comms()

    # end __init__()


  # ==================================================
  # ==================================================
  def read_config(self,cfg_file,process_name):
    '''
    Reads a configuration file with MOOSDB server info and
    plot-specific parameters, such as max range/depth, etc.

    Formats accepted: *.moos, *.yaml

    Updates `self.cfg` : a dictionary representation of the
    configuration file for the designated process_name;
    comments are excluded.
    '''

    try:

      if cfg_file.endswith('.moos'):
        logger.info('Reading config : *.moos file')
        with open(cfg_file,'r') as ff:
          cfg = ff.read()
          # drop full line comments, and inline comments
          cfg = '\n'.join([x.split('//')[0] for x in cfg.split('\n') if not x.strip().startswith('//')])

          if 'ServerHost' in cfg:
            try:
              new_server_host = cfg[cfg.find('ServerHost'):].split('\n')[0].split('=')[1].replace(' ','')
              self.server_host = new_server_host
              logger.info('Found Server Host : %s' % (self.server_host))
            except:
              logger.error(ansi.b_red + 'could not read Server Host Configuration' + ansi.reset)

          if 'ServerPort' in cfg:
            try:
              new_server_port = int(cfg[cfg.find('ServerPort'):].split('\n')[0].split('=')[1])
              self.server_port = new_server_port
              logger.info('Found Server Port : %s' % (self.server_port))
            except:
              logger.error(ansi.b_red + 'could not read Server Port Configuration' + ansi.reset)

          if not process_name == '':
            try:
              p_cfg = [x for x in cfg.split('ProcessConfig') if process_name in x.split('\n')[0]]
              logger.info('Valid process configurations found : %d' % (len(p_cfg)))
              len(p_cfg)>1 and logger.warn(ansi.yellow + 'Using last configuration entry only!' + ansi.reset)

              p_cfg = p_cfg[-1]
              p_cfg = [x.strip().replace('\t','') for x in p_cfg[p_cfg.find('{')+1:p_cfg.find('}')].split('\n')]
              p_cfg = [x.split('=',1) for x in p_cfg if not any([x=='', x.startswith('@')])]
              p_cfg = {x[0].strip().lower():x[1].strip() for x in p_cfg}

              for key in p_cfg:
                if p_cfg[key].isdigit():
                  p_cfg[key] = int(p_cfg[key])
                elif p_cfg[key].replace('.','',1).isdigit():
                  p_cfg[key] = float(p_cfg[key])
                elif p_cfg[key].lower()=='true':
                  p_cfg[key] = True
                elif p_cfg[key].lower()=='false':
                  p_cfg[key] = False

            except:
              logger.error(ansi.b_red + 'Could not read Process Configuration (.moos)' + ansi.reset)

          else:
            logger.warn('No process name given')

      elif cfg_file.endswith('.yaml'):
        logger.info('Reading config : YAML file')

        with open(cfg_file,'r') as ff:
          try:
            p_cfg = safe_load(ff)

            for key in list(p_cfg.keys()):
              if key.lower()=='serverhost':
                self.server_host = p_cfg.pop(key)
                logger.info('Found Server Host : %s' % (self.server_host))
              elif key.lower()=='serverport':
                self.server_port = p_cfg.pop(key)
                logger.info('Found Server Port : %s' % (self.server_port))

          except:
            logger.error(ansi.b_red + 'Could not read Process Configuration (.yaml)' + ansi.reset)

      self.cfg.update(p_cfg)

    except:
      logger.error(ansi.b_red + 'Could not process configuration file :' + ansi.red + cfg_file + ansi.reset)

    # return p_cfg


  # ==================================================
  # ==================================================
  def iterate(self):
    return self.handle_iterate()
  # ==================================================
  def handle_iterate(self,msg):
    return
  # ==================================================
  def handle_mail(self,msg):
    return
  # ==================================================
  def make_plots(self,msg):
    return


  # ==================================================
  # ==================================================
  def my_figure(**kwargs):
    '''
    Applies uPlot's default plot parameters to bokeh.plotting.figure()

    uPlot's defaults are stored as a dictionary in `self.plot_defaults`
    '''

    plot_defaults = self.plot_defaults

    for arg in list(kwargs.keys()):
        if arg in plot_defaults.keys():
            plot_defaults.pop(arg)

    kwargs.update(plot_defaults)

    return figure(**kwargs)





