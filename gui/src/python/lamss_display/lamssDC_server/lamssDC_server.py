#!/usr/bin/env python3

# system imports
import time
import argparse
import json
import subprocess
import logging

# networking/asio related imports
import asyncio
import websockets
import pymoos

# lamss python utils
# from uPlot.uPlotManager import uPlotManager
from lib_pylamss.Ansi import Ansi as ansi
from lib_pylamss import moos_config


# ==================================================
# ============ CONFIGURE LOGGING MODULE ============

logging.basicConfig(
  level=logging.DEBUG,
  format='%(asctime)s | %(name)s.%(funcName)-16s %(levelname)-8s : %(message)s',
  datefmt='[%Y-%m-%d %H:%M:%S]')
logging.Formatter.converter = time.gmtime

# disable all loggers from different files
for mod in ['asyncio','asyncio.coroutines','websockets.server','websockets.protocol']:
  logging.getLogger(mod).setLevel(logging.ERROR)

# lib_pybellhop has a custom handler to print 'plain'; set custom handler's level with .handlers[0]
# logging.getLogger('lib_pybellhop.read_env').handlers[0].setLevel(logging.ERROR)
logging.getLogger('lib_pybellhop.read_env').setLevel(logging.ERROR)

if __name__=="__main__":
  logger = logging.getLogger('lamssDC_server')
else:
  logger = logging.getLogger(__name__)


# # =========================================
# # ============ PARSE ARGUMENTS ============

ap = argparse.ArgumentParser(prog='lamssDC_server',
  description='Websocket Server for LAMSS Display Center plots')

ap.add_argument('moos_config', metavar='./config.moos', type=str, nargs='?',
                    help='path to the MOOS file',default='last.moos')

ap.add_argument('moos_name', metavar='name', type=str, nargs='?',
                    help='name',default='lamssDC_server')


ap.add_argument("-a", "--address", required=False,dest='ip',
  help="ipv4 address(es) of the lamssDC host computer",
  nargs='+',default=[])

# ap.add_argument("-r", "--replay", required=False,
#   help="enable replay mode", action='store_true')

# ap.add_argument("-s", "--sim", required=False,dest='sim',
#   help="vehicle simulator selection ",
#   default='macrura_sim')

ap.add_argument("-d", "--dry-run", required=False,
  help="dry-run for argument testing", action='store_true')


args = vars(ap.parse_args())

print(args)


# # ============ GET COMPUTER'S IP ============

my_ip = args['ip']

if len(my_ip) == 0:
  # no manual input given,
  # read IPv4 from system configuration

  sysname = subprocess.check_output(['uname','-s']).decode('utf-8')[:-1]

  if sysname=='Linux':
    my_ip = subprocess.check_output("ip a".split()).decode('utf-8').split('\n')
    my_ip = [x.split()[1] for x in my_ip if 'inet' in x and not 'inet6' in x]
    my_ip = [x.split('/')[0] for x in my_ip]

  elif sysname=='Darwin':
    my_ip = subprocess.check_output("ifconfig".split()).decode('utf-8').split('\n')
    my_ip = [x.split()[1] for x in my_ip if 'inet' in x and not 'inet6' in x]

  else:
    print('System name '+ansi.b_yellow+'%s'+ansi.reset+' note recognized!'%(sysname))
    print('Quitting')
    exit(1)

if not any([x in my_ip for x in ['localhost','127.0.0.1']]):
  my_ip.append('localhost')


# # ============ PROCESS OTHER ARGUMENTS ============

# is_replay = args['replay']

if args['dry_run']:
  print('launched using --dry-run')
  for key in args:
    print("   %-10s : %s" %(key, args[key]))
  exit()



# ====================================================
# ============ CONFIGURE WEBSOCKET SERVER ============

class lamssDC_server:
  '''
  This is the core lamssDC server, which wraps a pymoos
  client and a websocket server.

  pymoos client:
    - enables automated launch via pAntler without
      triggering pCoroner alerts
    - relays status reports to the controller community
      (typically topside)

  websocket server:
    - receives plot data or pre-packaged plots from
      uPlot modules, transmits to web clients
    - receives control interface input from web client,
      transmits update to other web clients and to
      associated uPlot module
  '''

  def __init__(self,*args,**kwargs):
    # Default MOOS server settings (override via config)
    self.server_host = 'localhost'
    self.server_port = 9000

    # Process args and read config
    self.name = args[1]
    self.cfg = {'config':args[0],
               }
    self.read_config()

    self.web_clients = set()
    self.uplot_clients = {}
    self.plots = {}
    self.plot_data = {}

    # Log pymoos app's configuration:
    self.log_config()

    # start pymoos.comms, with callbacks
    self.pmc = pymoos.comms()
    # self.pmc.set_on_connect_callback(self.on_connect)
    # self.pmc.set_on_mail_callback(self.on_new_mail)

    self.pmc.run(self.server_host,self.server_port,self.name)
    self.pmc.wait_until_connected(2000)


  # =================================================
  # moos_config parser in lib_pylamss for convenience
  def read_config(self):
    moos_config.read_config(self,self.cfg['config'],self.name)
  def log_config(self):
    moos_config.log_config(self)


  # =================================================
  # =================================================

  # =================================================
  async def register(self,websocket):
    user_type = await websocket.recv()
    # default handler is 'do-nothing' function
    handler = lambda x: None

    if user_type=='web_client':
      self.web_clients.add(websocket)
      handler = self.web_handler

      # Introduce small delay for client to finish loading
      await asyncio.sleep(0.2)
      # Then send any plots in the buffer
      for key in self.plots:
        await websocket.send('bokeh: '+self.plots[key])
      for key in self.plot_data:
        await websocket.send('plot_data: '+self.plot_data[key])


    elif user_type=='uplot_client':
      community = await websocket.recv()
      uplot_name = await websocket.recv()
      self.uplot_clients[websocket] = {'community':community,'name':uplot_name}
      logger.info(ansi.b_green+'%s :: %s has registered' %(community,uplot_name)+ansi.reset)
      handler = self.uplot_handler

    self.notify_pmc_clients()

    return handler


  # =================================================
  async def unregister(self,websocket):
    if websocket in self.web_clients:
      self.web_clients.remove(websocket)
    elif websocket in self.uplot_clients:
      community = self.uplot_clients[websocket]['community']
      uplot_name = self.uplot_clients[websocket]['name']
      self.uplot_clients.pop(websocket)
      logger.info(ansi.b_red+'%s :: %s has left' %(community,uplot_name)+ansi.reset)

    self.notify_pmc_clients()


  # =================================================
  async def notify_uplot(self,msg):
    if self.web_clients:  # asyncio.wait doesn't accept an empty list
      # logger.info('Calling notify uPlots')
      message = json.dumps(msg)

      if 'type' in msg and msg['type']=='plot_data':
        await asyncio.wait([user.send('plot_data: '+message) for user in self.web_clients])
      elif 'type' in msg and msg['type']=='bokeh':
        await asyncio.wait([user.send('bokeh: '+message) for user in self.web_clients])


  # =================================================
  def notify_pmc_clients(self):
    self.pmc.notify('DC_CLIENTS',
      'web_clients=%d,uplot_clients=%d'%(
        len(self.web_clients),
        len(self.uplot_clients)))


  # =================================================
  async def web_handler(self,websocket,data):

    if self.uplot_clients:  # asyncio.wait doesn't accept an empty list
      message = json.dumps(data)
      await asyncio.wait([user.send(message) for user in self.uplot_clients])


  # =================================================
  async def uplot_handler(self,websocket,data):

    if 'type' in data and data['type']=='plot_data':
      self.plot_data[data['target_id']] = json.dumps(data)
    else:
      # buffer messages regardless of whether USERS is empty
      self.plots[data['target_id']] = json.dumps(data)
    await self.notify_uplot(data)


  # =================================================
  async def ws_server(self,websocket, path):
    logger.info('calling ws_server for ' + str(websocket.remote_address))
    # register(websocket) sends user_event() to websocket
    handler = await self.register(websocket)
    try:

      # Handle incoming messages
      async for message in websocket:
        data = None
        try:
          data = json.loads(message)
          logger.info('Rx via ws : %s' % (
            (str(data)[:30]+'...') if len(str(data))>30 else str(data)))
        except:
          logger.error('Could not process websocket message from '+str(websocket.remote_address))
          logger.error('%s' % ((message[:60]+'...') if len(message)>60 else message) )
          # logger.error(message)

        if not data==None:
          await handler(websocket,data)

        # uplotman.handle_websocket(data)
        # if data["action"] == "minus":
        #     STATE["value"] -= 1
        #     await notify_state()
        # elif data["action"] == "plus":
        #     STATE["value"] += 1
        #     await notify_state()
        # else:
        #     logging.error("unsupported event: {}", data)

    except asyncio.exceptions.IncompleteReadError:
      logger.warning('Connection Failure : asyncio.exceptions.IncompleteReadError')
    except websockets.exceptions.ConnectionClosedError:
      logger.warning('Connection Failure : websockets.exceptions.ConnectionClosedError')

    finally:
      await self.unregister(websocket)


  # # =================================================
  # async def plot_manager():
  #   logger.info('calling plot_manager')
  #   while True:
  #     # asyncio.wait doesn't accept an empty list;
  #     # If doing replay, freeze replay if no users connected
  #     if self.USERS:
  #       # try:
  #       msgs = uplotman.iterate()
  #
  #       if not msgs==None:
  #         # if USERS:
  #           # # asyncio.wait doesn't accept an empty list
  #           # # log call when users are connected
  #           # logger.info('Calling notify uPlots')
  #         for it in msgs:
  #           if 'type' in it and it['type']=='plot_data':
  #             plot_data[it['target_id']] = json.dumps(it)
  #           else:
  #             # buffer messages regardless of whether USERS is empty
  #             plots[it['target_id']] = json.dumps(it)
  #           await notify_uplots(it)
  #
  #       # except:
  #       #   logger.error(ansi.b_red+'An error occurred!'+ansi.reset)
  #
  #     await asyncio.sleep(2)


if __name__=='__main__':

  ldc = lamssDC_server(args['moos_config'],args['moos_name'])

  logger.info("Binding to "+str(my_ip))

  start_server = websockets.serve(ldc.ws_server, my_ip, 50002)
  asyncio.get_event_loop().run_until_complete(start_server)

  asyncio.get_event_loop().run_forever()
