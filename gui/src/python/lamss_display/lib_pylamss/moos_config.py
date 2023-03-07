'''
LAMSS Tools For Reading MOOS Config Files In Pymoos Apps

Author : Oscar Viquez
'''

import yaml
import logging

from .Ansi import Ansi as ansi

logger = logging.getLogger(__name__)


# ==================================================
# ==================================================
def read_config(self,config,process_name):
  '''
  Reads a configuration file with MOOSDB server info and
  plot-specific parameters, such as max range/depth, etc.

  Formats accepted: *.moos, *.yaml

  Updates `self.cfg` : a dictionary representation of the
  configuration file for the designated process_name;
  comments are excluded.
  '''

  try:

    if config.endswith('.moos') or config.endswith('.plug'):
      logger.info(self.name + ' Reading config : *.moos file' )
      with open(config,'r') as ff:
        cfg = ff.read()
        # drop full line comments, and inline comments
        cfg = '\n'.join([x.split('//')[0] for x in cfg.split('\n') if not x.strip().startswith('//')])

        # Load core MOOS parameters
        if 'ServerHost' in cfg:
          try:
            new_server_host = cfg[cfg.find('ServerHost'):].split('\n')[0].split('=')[1].replace(' ','')
            self.server_host = new_server_host
            logger.info(self.name + ' Found Server Host : %s' % (self.server_host))
          except:
            logger.error(ansi.b_red + self.name + ' Could not read Server Host Configuration' + ansi.reset)

        if 'ServerPort' in cfg:
          try:
            new_server_port = int(cfg[cfg.find('ServerPort'):].split('\n')[0].split('=')[1])
            self.server_port = new_server_port
            logger.info(self.name + ' Found Server Port : %s' % (self.server_port))
          except:
            logger.error(ansi.b_red + self.name + ' Could not read Server Port Configuration' + ansi.reset)

        if 'Community' in cfg:
          try:
            new_community = cfg[cfg.find('Community'):].split('\n')[0].split('=')[1].replace(' ','')
            self.community = new_community
            logger.info(self.name + ' Found Community : %s' % (self.community))
          except:
            logger.error(ansi.b_red + self.name + ' Could not read Community Configuration' + ansi.reset)

        if 'MOOSTimeWarp' in cfg:
          try:
            new_time_warp = float(cfg[cfg.find('MOOSTimeWarp'):].split('\n')[0].split('=')[1])
            self.time_warp = new_time_warp
            logger.info(self.name + ' Found Time Warp : %s' % (self.time_warp))
          except:
            logger.error(ansi.b_red + self.name + ' Could not read Time Warp Configuration' + ansi.reset)

        if not process_name == '':
          try:
            p_cfg = [x for x in cfg.split('ProcessConfig') if process_name in x.split('\n')[0].split('=')[-1].strip()]
            #p_cfg = [x for x in cfg.split('ProcessConfig') if process_name in x.split('\n')[0]]
            logger.info(self.name + ' Valid process configurations found : %d' % (len(p_cfg)))
            len(p_cfg)>1 and logger.warning(ansi.yellow + self.name + ' Using last configuration entry only!' + ansi.reset)

            p_cfg = p_cfg[-1]
            p_cfg = [x.strip().replace('\t','') for x in p_cfg[p_cfg.find('{')+1:p_cfg.find('}')].split('\n')]
            p_cfg = [x.split('=',1) for x in p_cfg if not any([x=='', x.startswith('@')])]
            p_cfg = {x[0].strip().lower():x[1].strip() for x in p_cfg}

            for key in p_cfg:
              if p_cfg[key].isdigit():
                p_cfg[key] = int(p_cfg[key])
              elif p_cfg[key].replace('.','',1).isdigit() or (p_cfg[key].startswith('-') and p_cfg[key][1:].replace('.','',1).isdigit() ):
                p_cfg[key] = float(p_cfg[key])
              elif p_cfg[key].lower()=='true':
                p_cfg[key] = True
              elif p_cfg[key].lower()=='false':
                p_cfg[key] = False

          except:
            logger.error(ansi.b_red + self.name + ' Could not read Process Configuration (.moos)' + ansi.reset)

        else:
          logger.warning(self.name + ' No process name given')

    elif config.endswith('.yaml'):
      logger.info(self.name + ' Reading config : YAML file')

      with open(config,'r') as ff:
        try:
          p_cfg = yaml.safe_load(ff)

          for key in list(p_cfg.keys()):
            if key.lower()=='serverhost':
              self.server_host = p_cfg.pop(key)
              logger.info(self.name + ' Found Server Host : %s' % (self.server_host))
            elif key.lower()=='serverport':
              self.server_port = p_cfg.pop(key)
              logger.info(self.name + ' Found Server Port : %s' % (self.server_port))

        except:
          logger.error(ansi.b_red + self.name + ' Could not read Process Configuration (.yaml)' + ansi.reset)

    self.cfg.update(p_cfg)

  except:
    logger.error(ansi.b_red + self.name + ' Could not process configuration file : ' + ansi.reset
                 + ansi.red + config + ansi.reset)


# ==================================================
# ==================================================
def log_config(self):
  if hasattr(self,'cfg'):
    logger.debug('Configuration for %s:' % (self.name))
    for key in dict(self.cfg):
      logger.debug(' > ' + key +' : ' + str(self.cfg[key]))

  if hasattr(self,'vars_to_reg'):
    logger.debug('Variables %s will register for:' % (self.name))
    for var in list(self.vars_to_reg):
      logger.debug(' > ' + str(var))
