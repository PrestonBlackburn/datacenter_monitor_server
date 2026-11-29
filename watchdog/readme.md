# Watchdog Alerting

Handles some alerting for healthchecks io, specifically for the database. 

## Flows

#### DB Check
- Connect to existing postgres container
- Check that postgres is responsive
- Log out any issues or statuses
- Send ping to healthchecks.io
